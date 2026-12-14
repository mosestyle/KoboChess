#include "chess.hpp"
#include <cassert>
#include <iostream>
using namespace chess;
long perft(Pos p, int d) {
    if (!d)
        return 1;
    long n = 0;
    for (auto m : legal(p))
        n += perft(apply(p, m), d - 1);
    return n;
}
void play(Game &g, std::initializer_list<const char *> seq) {
    for (auto s : seq)
        assert(g.play(s));
}
int main() {
    assert(perft(initial(), 1) == 20);
    assert(perft(initial(), 2) == 400);
    assert(perft(initial(), 3) == 8902);
    assert(perft(initial(), 4) == 197281);
    std::cout << "PASS starting-position perft 1-4\n";
    Game g;
    play(g, {"f2f3", "e7e5", "g2g4", "d8h4"});
    assert(g.status() == "Checkmate - Black wins");
    assert(g.undo());
    assert(g.status().empty());
    assert(g.forward());
    assert(!g.status().empty());
    std::cout << "PASS checkmate, undo and redo\n";
    g = Game{};
    play(g, {"e2e4", "a7a6", "e4e5", "d7d5", "e5d6"});
    assert(!g.pos().b[index("d5")]);
    assert(g.pos().b[index("d6")] == P);
    assert(g.undo());
    assert(g.pos().ep == index("d6"));
    assert(g.forward());
    std::cout << "PASS en passant\n";
    g = Game{};
    play(g, {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "e1g1"});
    assert(g.pos().b[index("g1")] == K && g.pos().b[index("f1")] == R);
    assert(!(g.pos().castle & 3));
    std::cout << "PASS castling\n";
    Pos p;
    p.castle = 0;
    p.b[index("a7")] = P;
    p.b[index("e1")] = K;
    p.b[index("e8")] = -K;
    auto l = legal(p);
    int promotions = 0;
    for (auto m : l)
        if (m.from == index("a7")) {
            promotions++;
            assert(apply(p, m).b[index("a8")] == m.promo);
        }
    assert(promotions == 4);
    std::cout << "PASS four promotions\n";
    g = Game{};
    for (int i = 0; i < 2; i++)
        play(g, {"g1f3", "g8f6", "f3g1", "f6g8"});
    assert(g.claimable());
    for (int i = 0; i < 2; i++)
        play(g, {"g1f3", "g8f6", "f3g1", "f6g8"});
    assert(g.status() == "Draw - fivefold repetition");
    assert(!g.claimable() && !g.play("e2e4"));
    assert(g.undo() && g.claimable() && g.forward());
    std::cout << "PASS repetition\n";
    Pos stalemate;
    stalemate.castle = 0;
    stalemate.turn = -1;
    stalemate.b[index("a8")] = -K;
    stalemate.b[index("c6")] = K;
    stalemate.b[index("b6")] = Q;
    assert(legal(stalemate).empty() && !check(stalemate, -1));
    g = Game{};
    g.history = {stalemate};
    assert(g.status() == "Draw - stalemate");
    stalemate.b[index("b6")] = 0;
    assert(insufficient(stalemate));
    std::cout << "PASS stalemate and insufficient material\n";
    g = Game{};
    g.history.back().half = 100;
    assert(g.claimable() && g.status().empty());
    assert(g.play("e2e4") && !g.claimable());
    g.history.back().half = 150;
    assert(g.status() == "Draw - 75 moves");
    assert(!g.claimable());
    g = Game{};
    play(g, {"f2f3", "e7e5", "g2g4", "d8h4"});
    g.history.back().half = 150;
    assert(g.status() == "Checkmate - Black wins" && !g.claimable());
    Pos pinned;
    pinned.castle = 0;
    pinned.b[index("e1")] = K;
    pinned.b[index("a8")] = -K;
    pinned.b[index("e8")] = -R;
    pinned.b[index("e5")] = P;
    pinned.b[index("d5")] = -P;
    pinned.ep = index("d6");
    assert(epkey(pinned) == -1);
    pinned.b[index("e8")] = 0;
    assert(epkey(pinned) == index("d6"));
    std::cout << "PASS move-count draw rules\n";
    assert(fen(initial()) == "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    int previous = 21;
    for (int level = 1; level <= 9; level++) {
        auto m = choose(initial(), level, 4);
        auto moves = legal(initial());
        assert(std::find(moves.begin(), moves.end(), m) != moves.end());
        int period = 1;
        auto best = choose(initial(), level, 0);
        while (period <= 20 && !(choose(initial(), level, period) == best))
            ++period;
        assert(period < previous);
        previous = period;
    }
    std::cout << "PASS FEN and 9 engine levels\n";
}
