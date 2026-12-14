#pragma once
#include "chess.hpp"
#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>
#include <QRandomGenerator>
#ifdef Q_OS_LINUX
#include <sys/prctl.h>
#include <signal.h>
#include <unistd.h>
#endif

struct EngineResult {
    chess::Move move;
    bool stockfish = false;
};

class EngineProcess final : public QProcess {
#ifdef Q_OS_LINUX
    pid_t parentPid = getpid();
    void setupChildProcess() override {
        if (prctl(PR_SET_PDEATHSIG, SIGKILL) || getppid() != parentPid)
            _exit(126);
    }
#endif
};

// Each request gets a fresh process. Only this worker thread touches QProcess.
inline EngineResult engineMove(const chess::Game &game, int level, const QString &exe, bool hint,
                               const std::atomic_bool &cancel, int timeout = 1500) {
    using namespace chess;
    const auto &p = game.pos();
    const int strength = hint ? 9 : level;
    const int millis = hint ? 650 : 60 + strength * 80;
    const QFileInfo file(exe);
    if (!cancel && file.isFile() && file.isExecutable()) {
        EngineProcess proc;
        proc.setProgram(file.absoluteFilePath());
        proc.setWorkingDirectory(file.absolutePath());
        proc.setStandardErrorFile(QProcess::nullDevice());
        proc.start();
        QByteArray buffer;
        auto waitLine = [&](const QByteArray &token, int limit) -> QByteArray {
            QElapsedTimer timer;
            timer.start();
            while (!cancel && timer.elapsed() < limit) {
                buffer += proc.readAllStandardOutput();
                if (buffer.size() > 262144)
                    break;
                int i;
                while ((i = buffer.indexOf('\n')) >= 0) {
                    auto line = buffer.left(i).simplified();
                    buffer.remove(0, i + 1);
                    if (line == token || (token == "bestmove" && line.startsWith("bestmove ")))
                        return line;
                }
                if (proc.state() == QProcess::NotRunning)
                    break;
                proc.waitForReadyRead(30);
            }
            return {};
        };
        auto request = [&]() -> Move {
            if (!proc.waitForStarted(600) || cancel)
                return {};
            proc.write("uci\n");
            if (waitLine("uciok", timeout).isEmpty())
                return {};
            proc.write("setoption name Threads value 1\nsetoption name Hash value 8\n"
                       "setoption name Ponder value false\nsetoption name Skill Level value " +
                       QByteArray::number((strength - 1) * 20 / 8) + "\nucinewgame\nisready\n");
            if (waitLine("readyok", timeout).isEmpty())
                return {};
            QByteArray position("position startpos");
            if (!game.moves.empty())
                position += " moves";
            for (auto m : game.moves)
                position += " " + QByteArray::fromStdString(uci(m));
            proc.write(position + "\ngo movetime " + QByteArray::number(millis) + "\n");
            const auto reply = waitLine("bestmove", timeout + millis).split(' ');
            if (reply.size() != 2 && !(reply.size() == 4 && reply[2] == "ponder"))
                return {};
            for (auto m : legal(p))
                if (uci(m) == reply[1].toStdString())
                    return m;
            return {};
        };
        const Move move = request();
        if (proc.state() != QProcess::NotRunning) {
            proc.write("stop\nquit\n");
            if (!proc.waitForFinished(150)) {
                proc.kill();
                proc.waitForFinished(500);
            }
        }
        if (!cancel && on(move.from))
            return {move, true};
    }
    if (cancel)
        return {};
    return {choose(p, strength, QRandomGenerator::global()->generate(), &cancel), false};
}
