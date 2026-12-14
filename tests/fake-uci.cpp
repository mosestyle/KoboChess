#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>
int main() {
    const std::string mode = std::getenv("FAKE_MODE") ? std::getenv("FAKE_MODE") : "";
    std::string line;
    bool threads = false, hash = false, ponder = false, skill = false, position = false;
    while (std::getline(std::cin, line)) {
        if (line == "uci")
            std::cout << (mode == "init" ? "uciok-invalid" : "uciok") << std::endl;
        if (line == "setoption name Threads value 1")
            threads = true;
        if (line == "setoption name Hash value 8")
            hash = true;
        if (line == "setoption name Ponder value false")
            ponder = true;
        if (line == "setoption name Skill Level value 7")
            skill = true;
        if (line == "isready" && threads && hash && ponder && skill && mode != "ready")
            std::cout << "readyok" << std::endl;
        if (line == "position startpos moves e2e4")
            position = true;
        if (line == "go movetime 380" && position) {
            if (mode == "crash")
                return 3;
            if (mode == "timeout" || mode == "interrupt")
                std::this_thread::sleep_for(std::chrono::seconds(30));
            std::cout << (mode == "invalid" ? "bestmove e7e1" : "bestmove e7e5 ponder g1f3") << std::endl;
        }
        if (line == "quit")
            return 0;
    }
}
