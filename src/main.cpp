#include "engine.hpp"
#include <QtWidgets>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QPainterPath>
#include <QProcess>
#include <QElapsedTimer>
#include <QRandomGenerator>
#include <future>
#include <functional>
#include <chrono>
#ifdef TOUCH_REPLAY
#include "../tests/snow.hpp"
#endif
#ifdef Q_OS_LINUX
#include <fcntl.h>
#include <sys/ioctl.h>
#endif
using namespace chess;
static QString qs(const std::string &s) { return QString::fromStdString(s); }
class Board : public QWidget {
  public:
    Game *game;
    int selected = -1;
    bool flipped = false, showLegal = true;
    Move hint;
    std::function<void(int)> tapped;
    Board(Game *g) : game(g) {
        setAttribute(Qt::WA_OpaquePaintEvent);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setMinimumSize(240, 240);
    }
    QRect rectBoard() const {
        int cell = std::max(1, std::min(width() - 4, height() - 4) / 8);
        int size = cell * 8;
        return QRect((width() - size) / 2, (height() - size) / 2, size, size);
    }
    int squareAt(int row, int col) const { return flipped ? (7 - row) * 16 + 7 - col : row * 16 + col; }
    QPoint press;
    bool tracking = false;
    void mousePressEvent(QMouseEvent *e) override {
        tracking = e->button() == Qt::LeftButton && rectBoard().contains(e->pos());
        press = e->pos();
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (!tracking || e->button() != Qt::LeftButton)
            return;
        tracking = false;
        if ((press - e->pos()).manhattanLength() > rectBoard().width() / 16)
            return;
        auto r = rectBoard();
        if (r.contains(e->pos()) && tapped) {
            int c = (e->x() - r.x()) / (r.width() / 8), row = (e->y() - r.y()) / (r.height() / 8);
            tapped(squareAt(row, c));
        }
    }
    // Original, font-independent silhouettes, with contrasting outline on either square.
    void piece(QPainter &p, QRect rect, int value) {
        p.save();
        p.translate(rect.x(), rect.y());
        p.scale(rect.width() / 100.0, rect.height() / 100.0);
        bool white = value > 0;
        QColor fill = white ? Qt::white : QColor(20, 20, 20),
               edge = white ? QColor(20, 20, 20) : QColor(250, 250, 250);
        p.setPen(QPen(edge, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(fill);
        QPainterPath a;
        auto poly = [&](std::initializer_list<QPointF> pts) {
            QPolygonF q;
            for (auto v : pts)
                q << v;
            p.drawPolygon(q);
        };
        auto ellipse = [&](int x, int y, int w, int h) { p.drawEllipse(QRectF(x, y, w, h)); };
        int k = std::abs(value);
        if (k == P) {
            a.moveTo(36, 65);
            a.cubicTo(45, 53, 44, 43, 41, 38);
            a.lineTo(59, 38);
            a.cubicTo(56, 43, 55, 53, 64, 65);
            a.closeSubpath();
            p.drawPath(a);
            ellipse(36, 17, 28, 28);
        }
        if (k == R) {
            poly({{29, 19},
                  {40, 19},
                  {40, 30},
                  {45, 30},
                  {45, 19},
                  {55, 19},
                  {55, 30},
                  {60, 30},
                  {60, 19},
                  {71, 19},
                  {71, 40},
                  {63, 48},
                  {65, 67},
                  {35, 67},
                  {37, 48},
                  {29, 40}});
        }
        if (k == N) {
            a.moveTo(30, 67);
            a.cubicTo(30, 52, 43, 48, 50, 37);
            a.lineTo(36, 45);
            a.lineTo(25, 39);
            a.lineTo(40, 18);
            a.lineTo(45, 10);
            a.lineTo(53, 21);
            a.cubicTo(78, 22, 78, 49, 67, 67);
            a.closeSubpath();
            p.drawPath(a);
            p.setBrush(edge);
            p.drawEllipse(QPointF(45, 28), 2.6, 2.6);
            p.setBrush(fill);
        }
        if (k == B) {
            a.moveTo(36, 67);
            a.cubicTo(43, 54, 43, 48, 37, 42);
            a.cubicTo(23, 30, 43, 16, 50, 11);
            a.cubicTo(57, 16, 77, 30, 63, 42);
            a.cubicTo(57, 48, 57, 54, 64, 67);
            a.closeSubpath();
            p.drawPath(a);
            p.drawLine(QPointF(47, 32), QPointF(60, 20));
            ellipse(46, 8, 8, 8);
        }
        if (k == Q) {
            poly({{22, 25}, {37, 42}, {42, 20}, {50, 41}, {58, 20}, {63, 42}, {78, 25}, {66, 65}, {34, 65}});
            for (auto pt : {QPoint(22, 25), QPoint(42, 19), QPoint(58, 19), QPoint(78, 25)})
                ellipse(pt.x() - 4, pt.y() - 4, 8, 8);
        }
        if (k == K) {
            a.moveTo(34, 66);
            a.lineTo(31, 43);
            a.cubicTo(17, 25, 38, 19, 50, 36);
            a.cubicTo(62, 19, 83, 25, 69, 43);
            a.lineTo(66, 66);
            a.closeSubpath();
            p.drawPath(a);
            poly({{46, 8},
                  {54, 8},
                  {54, 15},
                  {62, 15},
                  {62, 23},
                  {54, 23},
                  {54, 33},
                  {46, 33},
                  {46, 23},
                  {38, 23},
                  {38, 15},
                  {46, 15}});
        }
        p.drawRoundedRect(QRectF(30, 64, 40, 9), 3, 3);
        p.drawRoundedRect(QRectF(24, 73, 52, 11), 3, 3);
        p.restore();
    }
    // Store the visible contents per display cell, including all overlays. Qt coalesces
    // pending damage even when the human move and engine startup happen in one event.
    struct Cell {
        int piece = 0;
        bool last = false, focus = false, target = false;
        bool operator==(const Cell &other) const {
            return piece == other.piece && last == other.last && focus == other.focus &&
                   target == other.target;
        }
    };
    std::array<Cell, 64> cells{};
    bool wasFlipped = false;
    void refreshCells() {
        const auto &pos = game->pos();
        const Move last = game->moves.empty() ? Move{} : game->moves.back();
        const bool inCheck = check(pos, pos.turn);
        std::array<bool, 128> targets{};
        if (selected >= 0 && showLegal)
            for (Move m : legal(pos))
                if (m.from == selected)
                    targets[m.to] = true;
        const auto r = rectBoard();
        const int c = r.width() / 8;
        QRegion dirty;
        for (int n = 0; n < 64; ++n) {
            int i = squareAt(n / 8, n % 8);
            Cell next{pos.b[i], i == last.from || i == last.to,
                      i == selected || i == hint.from || i == hint.to ||
                          (inCheck && pos.b[i] == pos.turn * K),
                      targets[i]};
            if (flipped != wasFlipped || !(cells[n] == next)) {
                cells[n] = next;
                dirty += QRect(r.x() + n % 8 * c, r.y() + n / 8 * c, c, c);
            }
        }
        wasFlipped = flipped;
        if (!dirty.isEmpty())
            update(dirty);
    }
    void paintEvent(QPaintEvent *event) override {
        QPainter p(this);
        p.fillRect(rect(), Qt::white);
        p.setRenderHint(QPainter::Antialiasing, true);
        auto r = rectBoard();
        int c = r.width() / 8;
        for (int row = 0; row < 8; row++)
            for (int col = 0; col < 8; col++) {
                int i = squareAt(row, col);
                QRect cell(r.x() + col * c, r.y() + row * c, c, c);
                if (!event->region().intersects(cell))
                    continue;
                const Cell &view = cells[row * 8 + col];
                bool dark = ((i >> 4) + (i & 7)) % 2;
                p.fillRect(cell, dark ? QColor(157, 157, 157) : QColor(255, 255, 255));
                if (view.last) {
                    p.setPen(
                        QPen(dark ? Qt::white : QColor(100, 100, 100), std::max(2, c / 30), Qt::DashLine));
                    p.setBrush(Qt::NoBrush);
                    p.drawRect(cell.adjusted(4, 4, -4, -4));
                }
                if (view.piece)
                    piece(p, cell.adjusted(c / 11, c / 11, -c / 11, -c / 11), view.piece);
                if (view.focus) {
                    p.setBrush(Qt::NoBrush);
                    p.setPen(QPen(Qt::black, std::max(3, c / 20)));
                    p.drawRect(cell.adjusted(3, 3, -3, -3));
                    p.setPen(QPen(Qt::white, std::max(1, c / 50)));
                    p.drawRect(cell.adjusted(7, 7, -7, -7));
                }
                if (view.target) {
                    p.setPen(QPen(Qt::black, 2));
                    p.setBrush(view.piece ? QBrush(Qt::NoBrush) : QBrush(Qt::black));
                    if (view.piece)
                        p.drawEllipse(cell.adjusted(c / 12, c / 12, -c / 12, -c / 12));
                    else
                        p.drawEllipse(cell.center(), std::max(3, c / 12), std::max(3, c / 12));
                }
                QFont f = p.font();
                f.setPixelSize(std::max(9, c / 7));
                p.setFont(f);
                p.setPen(dark ? Qt::white : Qt::black);
                if (col == 0)
                    p.drawText(cell.adjusted(3, 1, -1, -1), Qt::AlignLeft | Qt::AlignTop,
                               QString::number(8 - (i >> 4)));
                if (row == 7)
                    p.drawText(cell.adjusted(1, 1, -3, -1), Qt::AlignRight | Qt::AlignBottom,
                               qs(square(i).substr(0, 1)));
            }
        p.setPen(QPen(Qt::black, 2));
        p.setBrush(Qt::NoBrush);
        p.drawRect(r.adjusted(0, 0, -1, -1));
    }
};
class Window : public QWidget {
    Game game;
    Board *board;
    QLabel *top, *bottom, *clockLabel, *historyLabel;
    QPushButton *undoBtn, *redoBtn, *hintBtn, *newBtn, *settingsBtn, *drawBtn, *exitBtn, *flipBtn, *refreshBtn, *previousBtn, *nextBtn;
    Game reviewGame;
    int reviewPly = -1;
    bool refreshing = false, brightnessGesture = false, brightnessDragged = false;
    bool brightnessError = false;
    int brightness = 50, gestureBrightness = 50, gestureStartY = 0, gestureStartX = 0;
    QElapsedTimer brightnessThrottle;
    QTimer poll;
    std::future<EngineResult> future;
    int engineState = 0;
    bool busy = false, thinkingHint = false, vsAI = true, claimed = false;
    int human = 1, colourChoice = 0, level = 4;
    QString path, engine;
    bool sv = false, saveFailed = false, invalidSave = false;
    std::atomic_bool cancelled{false};
    void stopEngine() {
        poll.stop();
        cancelled = true;
        if (future.valid()) {
            future.wait();
            future = {};
        }
        busy = false;
    }
    QString tr2(const char *en, const char *se) const { return QString::fromUtf8(sv ? se : en); }
    QString statusText() {
        auto s = game.status();
        if (claimed)
            return tr2("Draw claimed", "Remi begärd");
        if (!s.empty()) {
            if (s == "Checkmate - Black wins")
                return tr2("Checkmate - Black wins", "Schackmatt - svart vinner");
            if (s == "Checkmate - White wins")
                return tr2("Checkmate - White wins", "Schackmatt - vit vinner");
            if (s == "Draw - stalemate")
                return tr2("Draw - stalemate", "Remi - patt");
            if (s == "Draw - insufficient material")
                return tr2("Draw - insufficient material", "Remi - otillräckligt material");
            if (s == "Draw - 75 moves")
                return tr2("Draw - 75 moves", "Remi - 75 drag");
            return tr2("Draw - fivefold repetition", "Remi - femfaldig upprepning");
        }
        return (game.pos().turn == 1 ? tr2("White to move", "Vits tur")
                                     : tr2("Black to move", "Svarts tur")) +
               (check(game.pos(), game.pos().turn) ? tr2(" · Check", " · Schack") : QString());
    }
    void save() {
        // Preserve unreadable or newer saves even if the user plays another game.
        if (invalidSave) {
            QFile original(path + "/game.json");
            if (!original.rename(original.fileName() + ".bak-" +
                                 QString::number(QDateTime::currentMSecsSinceEpoch()))) {
                saveFailed = true;
                return;
            }
            invalidSave = false;
        }
        QJsonObject j;
        j["version"] = 1;
        j["ai"] = vsAI;
        j["human"] = human;
        j["colourChoice"] = colourChoice;
        j["level"] = level;
        j["flip"] = board->flipped;
        j["legal"] = board->showLegal;
        j["sv"] = sv;
        j["claimed"] = claimed;
        QJsonArray a;
        for (auto m : game.moves)
            a.append(qs(uci(m)));
        j["moves"] = a;
        QSaveFile f(path + "/game.json");
        auto bytes = QJsonDocument(j).toJson(QJsonDocument::Compact);
        saveFailed = !f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() || !f.commit();
    }
    void load() {
        QFile f(path + "/game.json");
        if (!f.exists())
            return;
        invalidSave = true;
        if (!f.open(QIODevice::ReadOnly) || f.size() > 1024 * 1024)
            return;
        auto j = QJsonDocument::fromJson(f.readAll()).object();
        if (j["version"].toInt() != 1 || !j["moves"].isArray())
            return;
        Game g;
        for (auto v : j["moves"].toArray())
            if (!g.play(v.toString().toStdString()))
                return;
        invalidSave = false;
        game = std::move(g);
        vsAI = j["ai"].toBool(true);
        human = j["human"].toInt(1) == -1 ? -1 : 1;
        colourChoice = qBound(0, j["colourChoice"].toInt(human == 1 ? 0 : 1), 2);
        level = qBound(1, j["level"].toInt(4), 9);
        board->flipped = j["flip"].toBool();
        board->showLegal = j["legal"].toBool(true);
        sv = j["sv"].toBool();
        claimed = j["claimed"].toBool() && game.claimable();
    }
    bool over() { return claimed || !game.status().empty(); }
    void browse(int direction) {
        if (busy) return;
        int count = int(game.moves.size());
        int next = qBound(0, (reviewPly < 0 ? count : reviewPly) + direction, count);
        reviewPly = next == count ? -1 : next;
        reviewGame = Game{};
        for (int n = 0; n < next; ++n) reviewGame.play(game.moves[n]);
        board->selected = -1;
        board->hint = {};
        refresh();
    }
    void refresh() {
        board->game = reviewPly < 0 ? &game : &reviewGame;
        historyLabel->setText(QString("%1/%2").arg(reviewPly < 0 ? int(game.moves.size()) : reviewPly).arg(game.moves.size()));
        previousBtn->setEnabled(!busy && (reviewPly < 0 ? !game.moves.empty() : reviewPly > 0));
        nextBtn->setEnabled(!busy && reviewPly >= 0);
        top->setText(vsAI ? QString("%1 · %2 %3")
                                .arg(engineState == 1 ? QString("Stockfish")
                                     : engineState == 0 && QFileInfo(engine).isExecutable()
                                         ? QString("Stockfish?")
                                         : tr2("Local engine", "Lokal motor"))
                                .arg(tr2("Level", "Nivå"))
                                .arg(level)
                          : tr2("Two players", "Två spelare"));
        bottom->setText(
            reviewPly >= 0 ? tr2("Viewing history", "Visar historik") : busy ? (thinkingHint ? tr2("Finding hint…", "Söker tips…") : tr2("Thinking…", "Tänker…"))
                 : statusText() + (invalidSave  ? tr2(" · Invalid save", " · Ogiltig sparfil")
                                   : saveFailed ? tr2(" · Save failed", " · Kunde inte spara")
                                                : QString()));
        undoBtn->setEnabled(reviewPly < 0 && !busy && !game.moves.empty() && !(vsAI && human == -1 && game.moves.size() == 1));
        redoBtn->setEnabled(reviewPly < 0 && !busy && !game.redo.empty());
        hintBtn->setEnabled(reviewPly < 0 && !busy && !over());
        newBtn->setEnabled(!busy);
        settingsBtn->setEnabled(!busy);
        drawBtn->setVisible(reviewPly < 0 && !busy && !over() && game.claimable());
        refreshBtn->setText(tr2("Refresh", "Uppdatera"));
        exitBtn->setText(tr2("Exit", "Avsluta"));
        flipBtn->setText(tr2("Flip", "Vänd"));
        undoBtn->setText(tr2("Undo", "Ångra"));
        redoBtn->setText(tr2("Redo", "Gör om"));
        hintBtn->setText(tr2("Hint", "Tips"));
        newBtn->setText(tr2("New game", "Nytt parti"));
        settingsBtn->setText(tr2("Settings", "Inställn."));
        drawBtn->setText(tr2("Claim draw", "Begär remi"));
        board->refreshCells();
    }
    void startEngine(bool hint) {
        if (busy || over())
            return;
        busy = true;
        thinkingHint = hint;
        board->selected = -1;
        board->hint = {};
        cancelled = false;
        auto snapshot = game;
        auto e = engine;
        auto l = level;
        try {
            future = std::async(std::launch::async, [this, snapshot, e, l, hint]() {
                return engineMove(snapshot, l, e, hint, cancelled);
            });
        } catch (const std::system_error &) {
            future = std::async(std::launch::deferred, [] { return EngineResult{}; });
        }
        poll.start(100);
        refresh();
    }
    void maybeAI() {
        if (vsAI && game.pos().turn != human && !over())
            startEngine(false);
    }
    void clickSquare(int i) {
        if (reviewPly >= 0 || busy || over() || (vsAI && game.pos().turn != human))
            return;
        auto &p = game.pos();
        board->hint = {};
        if (side(p.b[i]) == p.turn) {
            board->selected = board->selected >= 0 ? -1 : i;
            board->refreshCells();
            return;
        }
        std::vector<Move> choices;
        for (auto m : legal(p))
            if (m.from == board->selected && m.to == i)
                choices.push_back(m);
        if (choices.empty()) {
            board->selected = -1;
            board->refreshCells();
            return;
        }
        Move m = choices.front();
        if (choices.size() > 1) {
            QStringList names{tr2("Queen", "Dam"), tr2("Rook", "Torn"), tr2("Bishop", "Löpare"),
                              tr2("Knight", "Springare")};
            bool ok;
            auto choice = QInputDialog::getItem(this, tr2("Promotion", "Förvandling"),
                                                tr2("Choose piece", "Välj pjäs"), names, 0, false, &ok);
            if (!ok)
                return;
            m = choices[names.indexOf(choice)];
        }
        if (game.play(m)) {
            board->selected = -1;
            save();
            refresh();
            maybeAI();
        }
    }
    void newGame() {
        QDialog dlg(this);
        dlg.setWindowTitle(tr2("New game", "Nytt parti"));
        QFormLayout form(&dlg);
        QComboBox mode, colour;
        QComboBox difficulty;
        mode.addItems({tr2("Computer", "Dator"), tr2("Two players", "Två spelare")});
        mode.setCurrentIndex(vsAI ? 0 : 1);
        colour.addItems({tr2("White", "Vit"), tr2("Black", "Svart"), tr2("Random", "Slumpmässig")});
        colour.setObjectName("newGameColour");
        colour.setCurrentIndex(colourChoice);
        for (int i = 1; i <= 9; ++i)
            difficulty.addItem(QString::number(i));
        difficulty.setCurrentIndex(level - 1);
        form.addRow(tr2("Opponent", "Motståndare"), &mode);
        form.addRow(tr2("Play as", "Spela som"), &colour);
        form.addRow(tr2("Level", "Nivå"), &difficulty);
        QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        buttons.button(QDialogButtonBox::Cancel)->setText(tr2("Cancel", "Avbryt"));
        form.addRow(&buttons);
        connect(&buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(&buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        if (dlg.exec() != QDialog::Accepted)
            return;
        reviewPly = -1;
        vsAI = mode.currentIndex() == 0;
        colourChoice = colour.currentIndex();
        human = colourChoice == 2   ? (QRandomGenerator::global()->bounded(2) ? 1 : -1)
                : colourChoice == 0 ? 1
                                             : -1;
        level = difficulty.currentIndex() + 1;
        engineState = 0;
        game = Game{};
        claimed = false;
        board->selected = -1;
        board->hint = {};
        board->flipped = vsAI && human == -1;
        save();
        refresh();
        maybeAI();
    }
    void settings() {
        QDialog dlg(this);
        dlg.setWindowTitle(tr2("Settings", "Inställningar"));
        QFormLayout form(&dlg);
        QCheckBox legalCheck(tr2("Show legal moves", "Visa tillåtna drag"));
        legalCheck.setChecked(board->showLegal);
        QComboBox lang;
        lang.addItems({"English", "Svenska"});
        lang.setCurrentIndex(sv ? 1 : 0);
        form.addRow(&legalCheck);
        form.addRow(tr2("Language", "Språk"), &lang);
        QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        buttons.button(QDialogButtonBox::Cancel)->setText(tr2("Cancel", "Avbryt"));
        form.addRow(&buttons);
        connect(&buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(&buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        if (dlg.exec() != QDialog::Accepted)
            return;
        sv = lang.currentIndex() == 1;
        board->showLegal = legalCheck.isChecked();
        save();
        refresh();
    }

  public:
    ~Window() override { stopEngine(); }
    Window(QString folder)
        : path(folder), engine(qEnvironmentVariableIsSet("KOBOCHESS_ENGINE")
                                   ? QString::fromLocal8Bit(qgetenv("KOBOCHESS_ENGINE"))
                                   : folder + "/stockfish") {
        QDir().mkpath(path);
        setWindowTitle("KoboChess");
        qApp->installEventFilter(this);
        auto *lay = new QVBoxLayout(this);
        lay->setContentsMargins(6, 5, 6, 6);
        lay->setSpacing(4);
        setAutoFillBackground(true);
        setAttribute(Qt::WA_OpaquePaintEvent);
        auto *header = new QGridLayout;
        clockLabel = new QLabel(QTime::currentTime().toString("HH:mm"));
        clockLabel->setObjectName("clock");
        auto *clockTimer = new QTimer(this);
        connect(clockTimer, &QTimer::timeout, this, [this] {
            const auto time = QTime::currentTime().toString("HH:mm");
            if (!brightnessGesture && clockLabel->text() != time) clockLabel->setText(time);
        });
        clockTimer->start(1000);
        refreshBtn = new QPushButton;
        refreshBtn->setObjectName("screenRefresh");
        top = new QLabel;
        exitBtn = new QPushButton("Exit");
        header->addWidget(clockLabel, 0, 0, Qt::AlignLeft);
        previousBtn = new QPushButton(QString(QChar(0x2039)));
        nextBtn = new QPushButton(QString(QChar(0x203a)));
        previousBtn->setObjectName("historyPrevious");
        nextBtn->setObjectName("historyNext");
        historyLabel = new QLabel;
        historyLabel->setAlignment(Qt::AlignCenter);
        auto *navigation = new QHBoxLayout;
        navigation->addWidget(previousBtn);
        navigation->addWidget(historyLabel);
        navigation->addWidget(nextBtn);
        header->addLayout(navigation, 0, 1);
        header->addWidget(exitBtn, 0, 2, Qt::AlignRight);
        for (int col = 0; col < 3; ++col) header->setColumnStretch(col, 1);
        lay->addLayout(header);
        board = new Board(&game);
        lay->addWidget(board, 1);
        bottom = new QLabel;
        bottom->setAlignment(Qt::AlignCenter);
        auto *status = new QHBoxLayout;
        status->addWidget(bottom, 1);
        status->addWidget(top, 1);
        top->setAlignment(Qt::AlignCenter);
        lay->addLayout(status);
        auto *first = new QHBoxLayout;
        undoBtn = new QPushButton;
        redoBtn = new QPushButton;
        hintBtn = new QPushButton;
        flipBtn = new QPushButton("Flip");
        for (auto b : {undoBtn, redoBtn, hintBtn, flipBtn})
            first->addWidget(b, 1);
        lay->addLayout(first);
        auto *second = new QHBoxLayout;
        newBtn = new QPushButton;
        settingsBtn = new QPushButton;
        drawBtn = new QPushButton;
        second->addWidget(newBtn, 2);
        second->addWidget(settingsBtn, 1);
        second->addWidget(refreshBtn, 1);
        status->addWidget(drawBtn);
        lay->addLayout(second);
        setStyleSheet(
            "QWidget{background:white;color:black;} QPushButton{background:#f5f5f5;border:1px solid "
            "#444;border-radius:4px;padding:5px;} QPushButton:disabled{color:#888;border-color:#aaa;} "
            "QPushButton:pressed{background:#bbb;}");
        board->tapped = [this](int i) { clickSquare(i); };
        connect(exitBtn, &QPushButton::clicked, this, &QWidget::close);
        connect(refreshBtn, &QPushButton::clicked, this, [this] { fullRefresh(); });
        connect(previousBtn, &QPushButton::clicked, this, [this] { browse(-1); });
        connect(nextBtn, &QPushButton::clicked, this, [this] { browse(1); });
        if (QGuiApplication::platformName() == "kobo") {
            QSettings conf("/mnt/onboard/.kobo/Kobo/Kobo eReader.conf", QSettings::IniFormat);
            brightness = qBound(0, conf.value("PowerOptions/FrontLightLevel", 50).toInt(), 100);
            if (!conf.value("PowerOptions/FrontLightState", true).toBool()) brightness = 0;
        }
        connect(flipBtn, &QPushButton::clicked, this, [this] {
            board->flipped = !board->flipped;
            save();
            board->refreshCells();
        });
        connect(newBtn, &QPushButton::clicked, this, [this] { newGame(); });
        connect(settingsBtn, &QPushButton::clicked, this, [this] { settings(); });
        connect(hintBtn, &QPushButton::clicked, this, [this] { startEngine(true); });
        connect(drawBtn, &QPushButton::clicked, this, [this] {
            claimed = true;
            save();
            refresh();
        });
        connect(undoBtn, &QPushButton::clicked, this, [this] {
            claimed = false;
            game.undo();
            if (vsAI && game.pos().turn != human && !game.moves.empty())
                game.undo();
            board->selected = -1;
            board->hint = {};
            save();
            refresh();
            maybeAI();
        });
        connect(redoBtn, &QPushButton::clicked, this, [this] {
            claimed = false;
            game.forward();
            if (vsAI && game.pos().turn != human && !game.redo.empty())
                game.forward();
            board->selected = -1;
            board->hint = {};
            save();
            refresh();
            maybeAI();
        });
        connect(&poll, &QTimer::timeout, this, [this] {
            if (!busy || future.wait_for(std::chrono::milliseconds(0)) == std::future_status::timeout)
                return;
            EngineResult result;
            try {
                result = future.get();
            } catch (...) {
                result = {};
            }
            if (!on(result.move.from))
                result.move = choose(game.pos(), 1);
            Move m = result.move;
            engineState = result.stockfish ? 1 : 2;
            poll.stop();
            busy = false;
            if (thinkingHint) {
                board->hint = m;
            } else if (game.play(m)) {
                save();
            }
            refresh();
        });
        load();
        refresh();
        QTimer::singleShot(0, this, [this] { maybeAI(); });
    }
    static bool failedCheck(int line) {
        qCritical() << "Smoke test failed at main.cpp line" << line;
        return false;
    }
    void finishRefresh() {
        repaint();
        for (auto child : findChildren<QWidget *>()) child->update();
        QTimer::singleShot(120, this, [this] {
            // Submit after Qt has flushed the repainted backing store. This
            // refreshes existing pixels only; ordinary move updates stay fast.
            panelCommand('R');
            refreshing = false;
            refreshBtn->setEnabled(true);
        });
    }
    void panelCommand(char command) {
#ifdef Q_OS_LINUX
        if (QGuiApplication::platformName() == "kobo") {
            bool ok = false;
            int fd = qEnvironmentVariableIntValue("KOBOCHESS_HEARTBEAT", &ok);
            if (!ok || fd < 3 || write(fd, &command, 1) != 1)
                qWarning("Panel request failed");
        }
#else
        Q_UNUSED(command);
#endif
    }
    void fullRefresh() {
        if (refreshing) return;
        refreshing = true;
        refreshBtn->setEnabled(false);
        finishRefresh();
    }
    bool setBrightness(int value) {
        value = qBound(0, value, 100);
#ifdef Q_OS_LINUX
        if (QGuiApplication::platformName() == "kobo") {
            const int fd = open("/dev/ntx_io", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
            if (fd < 0) return false;
            const int result = ioctl(fd, 241, value);
            ::close(fd);
            if (result != 0) return false;
        }
#endif
        brightness = value;
        return true;
    }
    bool captureGallery() {
        stopEngine();
        vsAI = false;
        game = Game{};
        board->flipped = false;
        refresh();
        QApplication::processEvents();
        if (!grab().save("board.png")) return false;
        for (auto move : {"e2e4", "c7c5", "g1f3", "d7d6"})
            if (!game.play(move)) return false;
        refresh();
        clickSquare(index("d2"));
        QApplication::processEvents();
        if (!grab().save("gameplay.png")) return false;
        bool captured = false;
        QTimer::singleShot(0, [&captured] {
            if (auto dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                QApplication::processEvents();
                captured = dlg->grab().save("settings.png");
                dlg->reject();
            }
        });
        settingsBtn->click();
        return captured;
    }
    bool smokeTest() {
        auto r = board->rectBoard();
        qInfo() << "Window" << size() << "board" << r << "touch" << exitBtn->size();
        if (grab().toImage().pixelColor(0, 0) != QColor(Qt::white) ||
            size() != QSize(1072, 1448) || r.width() < 1040 || r.width() != r.height() ||
            board->squareAt(7, 7) != 119 || board->squareAt(0, 0) != 0 ||
            board->grab().toImage().pixelColor(r.right() - 13, r.bottom() - 20).lightness() < 200 ||
            exitBtn->height() < 80 || !rect().contains(settingsBtn->geometry()))
            return failedCheck(__LINE__);
        for (int resolved : {1, -1}) {
            human = resolved;
            colourChoice = 2;
            save();
            Window restored(path);
            restored.stopEngine();
            if (restored.colourChoice != 2 || restored.human != resolved)
                return failedCheck(__LINE__);
            bool sawRandom = false;
            QTimer::singleShot(0, [&restored, &sawRandom] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dialog) return;
                auto colour = dialog->findChild<QComboBox *>("newGameColour");
                sawRandom = colour && colour->currentIndex() == 2;
                if (colour) colour->setCurrentIndex(0);
                dialog->reject();
            });
            restored.newGame();
            if (!sawRandom || restored.colourChoice != 2) return failedCheck(__LINE__);
        }
        human = 1;
        colourChoice = 0;
        vsAI = false;
        game = Game{};
        claimed = false;
        board->flipped = false;
        board->selected = -1;
#ifdef TOUCH_REPLAY
        SnowReplay panel;
#endif
        auto tap = [&](int i) {
            auto r = board->rectBoard();
            int c = r.width() / 8;
            QPoint pos(r.x() + (i & 7) * c + c / 2, r.y() + (i >> 4) * c + c / 2);
#ifdef TOUCH_REPLAY
            panel.tap(board->mapToGlobal(pos));
#else
            QMouseEvent down(QEvent::MouseButtonPress, QPointF(pos), Qt::LeftButton, Qt::LeftButton,
                             Qt::NoModifier);
            QApplication::sendEvent(board, &down);
            QMouseEvent e(QEvent::MouseButtonRelease, QPointF(pos), Qt::LeftButton, Qt::NoButton,
                          Qt::NoModifier);
            QApplication::sendEvent(board, &e);
#endif
        };
        tap(index("e2"));
        if (!board->cells[6 * 8 + 4].focus || !board->cells[4 * 8 + 4].target)
            return failedCheck(__LINE__);
        tap(index("d2"));
        if (board->selected >= 0 || !game.moves.empty()) return failedCheck(__LINE__);
        tap(index("e2"));
        tap(index("f5"));
        if (board->selected >= 0 || !game.moves.empty()) return failedCheck(__LINE__);
        tap(index("e2"));
        tap(index("e4"));
        if (game.moves.size() != 1 || uci(game.moves.back()) != "e2e4" ||
            board->cells[4 * 8 + 4].piece != P || !board->cells[4 * 8 + 4].last ||
            board->cells[4 * 8 + 4].target || board->cells[6 * 8 + 4].piece)
            return failedCheck(__LINE__);
        const auto liveFen = fen(game.pos());
        const auto savedBytes = [&] { QFile f(path + "/game.json"); f.open(QIODevice::ReadOnly); return f.readAll(); }();
        previousBtn->click();
        if (reviewPly != 0 || board->game != &reviewGame || reviewGame.moves.size() != 0 ||
            fen(game.pos()) != liveFen || game.moves.size() != 1) return failedCheck(__LINE__);
        nextBtn->click();
        QFile savedFile(path + "/game.json"); savedFile.open(QIODevice::ReadOnly);
        if (reviewPly != -1 || board->game != &game || fen(game.pos()) != liveFen ||
            savedFile.readAll() != savedBytes) return failedCheck(__LINE__);
        // A left-edge drag adjusts the light without selecting or moving a piece.
        brightness = 50;
        QPoint edge(10, board->height() / 2);
        QMouseEvent lightDown(QEvent::MouseButtonPress, QPointF(edge), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(board, &lightDown);
        QMouseEvent lightUp(QEvent::MouseButtonRelease, QPointF(edge - QPoint(0, 120)), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(board, &lightUp);
        if (brightness <= 50 || fen(game.pos()) != liveFen || board->selected >= 0) return failedCheck(__LINE__);
        const auto beforeRefresh = fen(game.pos());
        const auto moveCount = game.moves.size();
        refreshBtn->click();
        if (fen(game.pos()) != beforeRefresh || game.moves.size() != moveCount ||
            clockLabel->text().size() != 5 ||
            refreshBtn->geometry().top() <= board->geometry().bottom() ||
            qAbs(settingsBtn->width() - hintBtn->width()) > 5 ||
            qAbs(refreshBtn->width() - flipBtn->width()) > 5)
            return failedCheck(__LINE__);
        undoBtn->click();
        if (!game.moves.empty())
            return failedCheck(__LINE__);
        redoBtn->click();
        if (game.moves.size() != 1)
            return failedCheck(__LINE__);
        flipBtn->click();
        if (!board->flipped || board->squareAt(0, 0) != 119)
            return failedCheck(__LINE__);
        tap(index("d2"));
        tap(index("d4")); // physical d2,d4 -> e7,e5
        if (game.moves.size() != 2 || uci(game.moves.back()) != "e7e5" || saveFailed)
            return failedCheck(__LINE__);
        QTimer::singleShot(0, [] {
            if (auto dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                dlg->findChild<QComboBox *>()->setCurrentIndex(1);
                dlg->findChild<QCheckBox *>()->click();
                dlg->accept();
            }
        });
        settingsBtn->click();
        Window resumed(path);
        if (resumed.game.moves.size() != 2 || resumed.vsAI || !resumed.board->flipped || !resumed.sv ||
            resumed.board->showLegal || resumed.exitBtn->text() != QStringLiteral("Avsluta") ||
            fen(resumed.game.pos()) != fen(game.pos()))
            return failedCheck(__LINE__);
        QTimer::singleShot(0, [] {
            if (auto dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                dlg->accept();
        });
        newBtn->click();
        if (!game.moves.empty() || board->flipped || undoBtn->isEnabled() || over())
            return failedCheck(__LINE__);
        for (int repeat = 0; repeat < 2; ++repeat)
            for (auto move : {"g1f3", "g8f6", "f3g1", "f6g8"})
                if (!game.play(move))
                    return failedCheck(__LINE__);
        refresh();
        if (!drawBtn->isVisible() || over())
            return failedCheck(__LINE__);
        drawBtn->click();
        Window drawn(path);
        if (!drawn.claimed || !drawn.over() || drawn.game.moves.size() != 8)
            return failedCheck(__LINE__);
        undoBtn->click();
        if (over() || game.moves.size() != 7)
            return failedCheck(__LINE__);
        QFile bad(path + "/game.json");
        if (!bad.open(QIODevice::WriteOnly) || bad.write("broken") != 6)
            return failedCheck(__LINE__);
        bad.close();
        Window corrupt(path);
        corrupt.close();
        if (!corrupt.invalidSave || bad.size() != 6)
            return failedCheck(__LINE__);
        corrupt.vsAI = false;
        corrupt.clickSquare(index("e2"));
        corrupt.clickSquare(index("e4"));
        corrupt.stopEngine();
        if (corrupt.saveFailed || corrupt.invalidSave ||
            QDir(path).entryList({"game.json.bak-*"}).size() != 1)
            return failedCheck(__LINE__);
        QKeyEvent power(QEvent::KeyPress, Qt::Key_PowerDown, Qt::NoModifier);
        QApplication::sendEvent(this, &power);
        QApplication::processEvents();
        return !isVisible() || failedCheck(__LINE__);
    }
    bool engineSmoke(bool expectStockfish, bool interrupt) {
        clickSquare(index("e2"));
        clickSquare(index("e4"));
        if (!busy)
            return failedCheck(__LINE__);
        QElapsedTimer timer;
        timer.start();
        while (busy && timer.elapsed() < (interrupt ? 200 : 8000)) {
            QApplication::processEvents();
            QThread::msleep(10);
        }
        if (interrupt) {
            if (!busy)
                return failedCheck(__LINE__);
            timer.restart();
            exitBtn->click();
            if (busy || future.valid() || timer.elapsed() > 1200)
                return failedCheck(__LINE__);
            qputenv("FAKE_MODE", "valid");
            Window resumed(path);
            if (resumed.game.moves.size() != 1 || resumed.game.pos().turn != -1 || resumed.invalidSave)
                return failedCheck(__LINE__);
            timer.restart();
            while (resumed.game.moves.size() == 1 && timer.elapsed() < 4000) {
                QApplication::processEvents();
                QThread::msleep(10);
            }
            return resumed.engineState == 1 && resumed.game.moves.size() == 2 &&
                   uci(resumed.game.moves.back()) == "e7e5";
        }
        return !busy && (engineState == 1) == expectStockfish && game.moves.size() == 2 && !saveFailed;
    }
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.fillRect(rect(), Qt::white);
    }
    void resizeEvent(QResizeEvent *) override {
        QFont f = font();
        f.setPixelSize(qMax(13, width() / 43));
        setFont(f);
        for (auto label : findChildren<QLabel *>())
            label->setFont(f);
        for (auto b : findChildren<QPushButton *>()) {
            b->setFont(f);
            b->setMinimumHeight(qMax(38, width() / 12));
            b->setMinimumWidth(qMax(64, width() / 7));
        }
    }
    bool eventFilter(QObject *watched, QEvent *event) override {
        if (!isVisible()) return false;
        if (event->type() == QEvent::TouchBegin || event->type() == QEvent::MouseButtonPress ||
            event->type() == QEvent::KeyPress)
            lastInput.restart();
        if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseMove ||
            event->type() == QEvent::MouseButtonRelease) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            auto *widget = qobject_cast<QWidget *>(watched);
            if (widget) {
                QPoint point = widget->mapTo(this, mouse->pos());
                if (event->type() == QEvent::MouseButtonPress && mouse->button() == Qt::LeftButton &&
                    widget == board && point.x() < qMax(36, width() / 20) && !refreshing) {
                    brightnessGesture = true;
                    brightnessDragged = false;
                    gestureStartY = point.y();
                    gestureStartX = point.x();
                    brightnessError = false;
                    gestureBrightness = brightness;
                    brightnessThrottle.invalidate();
                    return true;
                }
                if (brightnessGesture) {
                    int distance = gestureStartY - point.y();
                    if (qAbs(distance) > 24) brightnessDragged = true;
                    if (brightnessDragged && (!brightnessThrottle.isValid() || brightnessThrottle.elapsed() > 80 ||
                                               event->type() == QEvent::MouseButtonRelease)) {
                        if (!setBrightness(gestureBrightness + distance * 100 / qMax(1, height() * 2 / 3))) {
                            brightnessError = true;
                            qWarning("Frontlight adjustment unavailable");
                        }
                        brightnessThrottle.restart();
                    }
                    if (event->type() == QEvent::MouseButtonRelease) {
                        brightnessGesture = false;
                        if (brightnessDragged) {
                            bottom->setText(brightnessError ? tr2("Brightness unavailable", "Ljusstyrka ej tillganglig") : tr2("Brightness", "Ljusstyrka") + QString(" %1%").arg(brightness));
                            QTimer::singleShot(1500, this, [this] { refresh(); });
                        } else if (qAbs(point.x() - gestureStartX) + qAbs(point.y() - gestureStartY) <= 24) {
                            QPoint local = board->mapFrom(this, point);
                            QRect r = board->rectBoard();
                            if (r.contains(local)) clickSquare(board->squareAt((local.y()-r.y())/(r.height()/8),
                                                                            (local.x()-r.x())/(r.width()/8)));
                        }
                    }
                    return true;
                }
            }
        }
        if (event->type() == QEvent::KeyPress) {
            auto key = static_cast<QKeyEvent *>(event);
            // Rain92's Key_Power and Key_SleepCover. Let Nickel manage actual suspend.
            if (key->key() == Qt::Key_PowerDown || key->key() == Qt::Key_PowerOff + 10000) {
                if (!key->isAutoRepeat())
                    QTimer::singleShot(0, this, [this] {
                        if (auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                            dialog->reject();
                        close();
                    });
                return true;
            }
        }
        return false;
    }
    QElapsedTimer lastInput;

    void closeEvent(QCloseEvent *e) override {
        stopEngine();
        if (saveFailed)
            save();
        e->accept();
    }
};
int main(int argc, char **argv) {
    QApplication::setAttribute(Qt::AA_DisableHighDpiScaling);
    QApplication app(argc, argv);
    if (!app.primaryScreen())
        return 2;
    QFont uiFont = app.font();
    uiFont.setPixelSize(qBound(13, app.primaryScreen()->geometry().width() / 43, 26));
    app.setFont(uiFont);
    app.setStyle("Fusion");
    app.setEffectEnabled(Qt::UI_AnimateCombo, false);
    app.setEffectEnabled(Qt::UI_AnimateMenu, false);
    const int target = qMax(36, app.primaryScreen()->geometry().width() / 13);
    app.setStyleSheet(QString("QDialog QPushButton,QComboBox,QCheckBox,QComboBox QAbstractItemView::item"
                              "{min-height:%1px;} QCheckBox::indicator{width:%2px;height:%2px;}")
                          .arg(target)
                          .arg(target / 2));
    QString folder = QCoreApplication::applicationDirPath();
    if (qEnvironmentVariableIsSet("KOBOCHESS_DATA"))
        folder = QString::fromLocal8Bit(qgetenv("KOBOCHESS_DATA"));
    if (app.arguments().contains("--smoke-test")) {
        if (app.arguments().contains("--check-qpa")) {
            QPluginLoader kobo(QCoreApplication::applicationDirPath() + "/qt/plugins/platforms/libkobo.so");
            kobo.setLoadHints(QLibrary::ResolveAllSymbolsHint);
            if (!kobo.load() || !kobo.instance()) {
                qCritical() << kobo.errorString();
                return 3;
            }
            qInfo() << "Kobo plugin loaded" << kobo.metaData()["MetaData"];
        }
        QTemporaryDir tmp;
        if (!tmp.isValid())
            return 2;
        Window w(tmp.path());
        w.setWindowFlag(Qt::FramelessWindowHint);
        w.move(0, 0);
        w.resize(1072, 1448);
        w.show();
        app.processEvents();
        if (app.arguments().contains("--capture-gallery"))
            return w.captureGallery() ? 0 : 4;
        if (app.arguments().contains("--capture") && !w.grab().save("board.png"))
            return 4;
        if (app.arguments().contains("--uci-test"))
            return w.engineSmoke(app.arguments().contains("--expect-stockfish"),
                                 app.arguments().contains("--interrupt"))
                       ? 0
                       : 1;
        return w.smokeTest() ? 0 : 1;
    }
    Window w(folder);
#ifdef Q_OS_LINUX
    QTimer heartbeat;
    if (app.platformName() == "kobo") {
        bool ok;
        int fd = qEnvironmentVariableIntValue("KOBOCHESS_HEARTBEAT", &ok);
        if (!ok || fd < 3 || fcntl(fd, F_SETFD, FD_CLOEXEC) < 0 || write(fd, ".", 1) != 1)
            return 3;
        bool replyOk = false;
        int replyFd = qEnvironmentVariableIntValue("KOBOCHESS_DISPLAY_REPLY", &replyOk);
        if (!replyOk || replyFd < 3 || fcntl(replyFd, F_SETFD, FD_CLOEXEC) < 0 ||
            fcntl(replyFd, F_SETFL, O_NONBLOCK) < 0) return 3;
        auto *reply = new QSocketNotifier(replyFd, QSocketNotifier::Read, &w);
        QObject::connect(reply, &QSocketNotifier::activated, &w, [&w, replyFd] {
            char data[32];
            ssize_t n;
            while ((n = read(replyFd, data, sizeof(data))) > 0)
                for (ssize_t i = 0; i < n; ++i) if (data[i] == 'C') w.finishRefresh();
        });
        w.lastInput.start();
        QObject::connect(&heartbeat, &QTimer::timeout, &w, [fd] {
            if (write(fd, ".", 1) != 1)
                QApplication::quit();
        });
        heartbeat.start(5000);
    }
#endif
    if (app.arguments().contains("--windowed")) {
        w.resize(540, 730);
        w.show();
    } else
        w.showFullScreen();
    return app.exec();
}
