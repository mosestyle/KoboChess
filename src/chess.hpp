#pragma once
#include <array>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <atomic>
namespace chess {
// 0x88 board; a8=0, h1=119. Positive white, negative black.
enum { P = 1, N, B, R, Q, K };
struct Move {
    int from = -1, to = -1, promo = 0, flag = 0;
    bool operator==(const Move &m) const {
        return from == m.from && to == m.to && promo == m.promo && flag == m.flag;
    }
};
struct Pos {
    std::array<int, 128> b{};
    int turn = 1, castle = 15, ep = -1, half = 0, full = 1;
};
inline bool on(int i) { return i >= 0 && i < 128 && !(i & 0x88); }
inline int side(int p) { return (p > 0) - (p < 0); }
inline std::string square(int i) {
    return on(i) ? std::string(1, 'a' + (i & 7)) + char('8' - (i >> 4)) : "-";
}
inline int index(const std::string &s) {
    if (s.size() != 2 || s[0] < 'a' || s[0] > 'h' || s[1] < '1' || s[1] > '8')
        return -1;
    return ('8' - s[1]) * 16 + s[0] - 'a';
}
inline std::string uci(Move m) {
    return square(m.from) + square(m.to) + (m.promo ? std::string(1, " pnbrqk"[m.promo]) : "");
}
inline Pos initial() {
    Pos p;
    int back[] = {R, N, B, Q, K, B, N, R};
    for (int c = 0; c < 8; c++) {
        p.b[c] = -back[c];
        p.b[16 + c] = -P;
        p.b[96 + c] = P;
        p.b[112 + c] = back[c];
    }
    return p;
}
inline const std::vector<int> &dirs(int p) {
    static const std::vector<int> n{-33, -31, -18, -14, 14, 18, 31, 33}, b{-17, -15, 15, 17},
        r{-16, -1, 1, 16}, q{-17, -16, -15, -1, 1, 15, 16, 17};
    return p == N ? n : p == B ? b : p == R ? r : q;
}
inline bool attacked(const Pos &p, int t, int by) {
    for (int f = 0; f < 128; f++) {
        if (!on(f) || side(p.b[f]) != by)
            continue;
        int k = std::abs(p.b[f]);
        if (k == P) {
            if (t == f - 16 * by - 1 || t == f - 16 * by + 1)
                return true;
            continue;
        }
        for (int d : dirs(k))
            for (int x = f + d; on(x); x += d) {
                if (x == t)
                    return true;
                if (p.b[x] || k == N || k == K)
                    break;
            }
    }
    return false;
}
inline bool check(const Pos &p, int color) {
    for (int i = 0; i < 128; i++)
        if (on(i) && p.b[i] == color * K)
            return attacked(p, i, -color);
    return true;
}
inline int rookbit(int i) { return i == 119 ? 1 : i == 112 ? 2 : i == 7 ? 4 : i == 0 ? 8 : 0; }
inline Pos apply(const Pos &p, Move m) {
    Pos n = p;
    int piece = p.b[m.from], cap = p.b[m.to];
    n.b[m.from] = 0;
    n.b[m.to] = m.promo ? p.turn * m.promo : piece;
    if (m.flag == 1)
        n.b[m.to + 16 * p.turn] = 0;
    if (m.flag == 2) {
        int rf = m.to > m.from ? m.from + 3 : m.from - 4, rt = m.to > m.from ? m.from + 1 : m.from - 1;
        n.b[rt] = n.b[rf];
        n.b[rf] = 0;
    }
    if (piece == K)
        n.castle &= ~3;
    if (piece == -K)
        n.castle &= ~12;
    if (std::abs(piece) == R)
        n.castle &= ~rookbit(m.from);
    if (std::abs(cap) == R)
        n.castle &= ~rookbit(m.to);
    n.ep = std::abs(piece) == P && std::abs(m.to - m.from) == 32 ? (m.to + m.from) / 2 : -1;
    n.half = std::abs(piece) == P || cap || m.flag == 1 ? 0 : p.half + 1;
    n.full = p.full + (p.turn == -1);
    n.turn = -p.turn;
    return n;
}
inline std::vector<Move> legal(const Pos &p) {
    std::vector<Move> out;
    int s = p.turn;
    for (int f = 0; f < 128; f++) {
        if (!on(f) || side(p.b[f]) != s)
            continue;
        int k = std::abs(p.b[f]);
        auto add = [&](int t, int flag = 0) {
            if (std::abs(p.b[t]) == K)
                return;
            auto push = [&](int pr) {
                Move m{f, t, pr, flag};
                if (!check(apply(p, m), s))
                    out.push_back(m);
            };
            if (k == P && (t >> 4 == 0 || t >> 4 == 7)) {
                for (int pr : {Q, R, B, N})
                    push(pr);
            } else
                push(0);
        };
        if (k == P) {
            int t = f - 16 * s;
            if (on(t) && !p.b[t]) {
                add(t);
                int u = t - 16 * s;
                if ((f >> 4) == (s == 1 ? 6 : 1) && !p.b[u])
                    add(u);
            }
            for (int d : {-1, 1}) {
                int u = t + d;
                if (!on(u))
                    continue;
                if (side(p.b[u]) == -s)
                    add(u);
                else if (u == p.ep && !p.b[u] && p.b[u + 16 * s] == -s * P)
                    add(u, 1);
            }
        } else {
            for (int d : dirs(k))
                for (int t = f + d; on(t); t += d) {
                    if (side(p.b[t]) == s)
                        break;
                    add(t);
                    if (p.b[t] || k == N || k == K)
                        break;
                }
            int home = s == 1 ? 116 : 4;
            if (k == K && f == home && !check(p, s)) {
                int bits = s == 1 ? 1 : 4;
                if ((p.castle & bits) && p.b[f + 3] == s * R && !p.b[f + 1] && !p.b[f + 2] &&
                    !attacked(p, f + 1, -s) && !attacked(p, f + 2, -s))
                    add(f + 2, 2);
                if ((p.castle & (bits * 2)) && p.b[f - 4] == s * R && !p.b[f - 1] && !p.b[f - 2] &&
                    !p.b[f - 3] && !attacked(p, f - 1, -s) && !attacked(p, f - 2, -s))
                    add(f - 2, 2);
            }
        }
    }
    return out;
}
inline bool insufficient(const Pos &p) {
    int count = 0, bc = -1;
    bool allB = true;
    for (int i = 0; i < 128; i++)
        if (on(i) && p.b[i] && std::abs(p.b[i]) != K) {
            int k = std::abs(p.b[i]);
            if (k == P || k == Q || k == R)
                return false;
            count++;
            if (k != B)
                allB = false;
            else {
                int c = ((i >> 4) + (i & 7)) % 2;
                if (bc >= 0 && bc != c)
                    allB = false;
                bc = c;
            }
        }
    return count <= 1 || allB;
}
inline int epkey(const Pos &p) {
    if (p.ep >= 0)
        for (auto m : legal(p))
            if (m.flag == 1)
                return p.ep;
    return -1;
}
inline bool same(const Pos &a, const Pos &b) {
    return a.b == b.b && a.turn == b.turn && a.castle == b.castle && epkey(a) == epkey(b);
}
struct Game {
    std::vector<Pos> history{initial()};
    std::vector<Move> moves, redo;
    const Pos &pos() const { return history.back(); }
    int repeats() const {
        int n = 0;
        for (auto &x : history)
            if (same(x, pos()))
                n++;
        return n;
    }
    std::string status() const {
        auto l = legal(pos());
        if (l.empty())
            return check(pos(), pos().turn)
                       ? (pos().turn == 1 ? "Checkmate - Black wins" : "Checkmate - White wins")
                       : "Draw - stalemate";
        if (insufficient(pos()))
            return "Draw - insufficient material";
        if (pos().half >= 150)
            return "Draw - 75 moves";
        if (repeats() >= 5)
            return "Draw - fivefold repetition";
        return "";
    }
    bool claimable() const { return (pos().half >= 100 || repeats() >= 3) && status().empty(); }
    bool play(Move m, bool clear = true) {
        if (!status().empty())
            return false;
        auto l = legal(pos());
        if (std::find(l.begin(), l.end(), m) == l.end())
            return false;
        history.push_back(apply(pos(), m));
        moves.push_back(m);
        if (clear)
            redo.clear();
        return true;
    }
    bool play(const std::string &s) {
        for (auto m : legal(pos()))
            if (uci(m) == s)
                return play(m);
        return false;
    }
    bool undo() {
        if (moves.empty())
            return false;
        redo.push_back(moves.back());
        moves.pop_back();
        history.pop_back();
        return true;
    }
    bool forward() {
        if (redo.empty())
            return false;
        auto m = redo.back();
        if (!play(m, false))
            return false;
        redo.pop_back();
        return true;
    }
};
inline std::string fen(const Pos &p) {
    std::string s;
    for (int r = 0; r < 8; r++) {
        int empty = 0;
        for (int c = 0; c < 8; c++) {
            int v = p.b[r * 16 + c];
            if (!v) {
                empty++;
                continue;
            }
            if (empty) {
                s += char('0' + empty);
                empty = 0;
            }
            s += (v > 0 ? " PNBRQK" : " pnbrqk")[std::abs(v)];
        }
        if (empty)
            s += char('0' + empty);
        if (r != 7)
            s += '/';
    }
    s += p.turn == 1 ? " w " : " b ";
    if (!p.castle)
        s += '-';
    else
        for (int i = 0; i < 4; i++)
            if (p.castle & (1 << i))
                s += "KQkq"[i];
    return s + " " + square(p.ep) + " " + std::to_string(p.half) + " " + std::to_string(p.full);
}
inline int evaluate(const Pos &p) {
    static const int val[] = {0, 100, 320, 330, 500, 900, 0};
    int v = 0;
    for (int i = 0; i < 128; i++)
        if (on(i) && p.b[i]) {
            int k = std::abs(p.b[i]), s = side(p.b[i]);
            int center = 14 - std::abs(2 * (i & 7) - 7) - std::abs(2 * (i >> 4) - 7);
            v += s * (val[k] + (k == N || k == B ? 3 * center
                                : k == P         ? 2 * center + 4 * (s == 1 ? 6 - (i >> 4) : (i >> 4) - 1)
                                                 : 0));
        }
    return v * p.turn;
}
inline int search(const Pos &p, int depth, int a, int b, int ply, const std::atomic_bool *cancel) {
    auto l = legal(p);
    if (l.empty())
        return check(p, p.turn) ? -30000 + ply : 0;
    if (insufficient(p) || p.half >= 150)
        return 0;
    if (depth <= 0)
        return evaluate(p);
    std::stable_sort(l.begin(), l.end(), [&](Move x, Move y) {
        return std::abs(p.b[x.to]) * 10 + x.promo > std::abs(p.b[y.to]) * 10 + y.promo;
    });
    int best = -32000;
    for (auto m : l) {
        if (cancel && cancel->load())
            return 0;
        int score = -search(apply(p, m), depth - 1, -b, -a, ply + 1, cancel);
        best = std::max(best, score);
        a = std::max(a, score);
        if (a >= b)
            break;
    }
    return best;
}
inline Move choose(const Pos &p, int level, unsigned seed = 1, const std::atomic_bool *cancel = nullptr) {
    auto l = legal(p);
    if (l.empty())
        return {};
    level = std::max(1, std::min(9, level));
    int depth = 1 + (level - 1) / 3;
    std::vector<std::pair<int, Move>> ranked;
    for (auto m : l) {
        if (cancel && cancel->load())
            return {};
        ranked.push_back({-search(apply(p, m), depth - 1, -32000, 32000, 1, cancel), m});
    }
    std::stable_sort(ranked.begin(), ranked.end(),
                     [](const auto &a, const auto &b) { return a.first > b.first; });
    static constexpr int pools[] = {14, 10, 8, 6, 5, 4, 3, 2, 1};
    int pool = std::min<int>(ranked.size(), pools[level - 1]);
    return ranked[seed % pool].second;
}
} // namespace chess
