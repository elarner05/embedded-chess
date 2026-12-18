#include "Engine.h"
#include "Game.h"

namespace {
constexpr int MATE_SCORE = 30000;
constexpr int INFINITY_SCORE = 31000;
constexpr uint8_t MAX_SEARCH_DEPTH = 6;
constexpr uint8_t QUIESCENCE_DEPTH = 2;
static_assert(sizeof(Position) <= 80, "Search positions must stay compact on AVR");

enum PieceKind { PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING };

uint8_t kind(Piece piece) {
  return piece >= BPAWN ? piece - BPAWN : piece - WPAWN;
}

int evaluate(const Position &position) {
  constexpr int values[] = {100, 320, 335, 500, 930, 0};
  int score = 0;
  uint8_t phase = 0;
  for (int y = 0; y < 8; ++y) {
    for (int x = 0; x < 8; ++x) {
      const Piece piece = position.board[y][x];
      if (piece == BLANK_SPACE) continue;

      const bool black = piece >= BPAWN;
      const int rank = black ? y : 7 - y;
      const int fileCenter = min(x, 7 - x);
      const int center = fileCenter + min(y, 7 - y);
      const uint8_t type = kind(piece);
      int value = values[type];
      switch (type) {
        case PAWN: value += 5 * rank + 3 * fileCenter; break;
        case KNIGHT: value += 10 * center; ++phase; break;
        case BISHOP: value += 6 * center; ++phase; break;
        case ROOK: value += rank == 6 ? 20 : 2 * fileCenter; phase += 2; break;
        case QUEEN: value += 2 * center; phase += 4; break;
      }
      score += black ? -value : value;
    }
  }
  const int middleGame = min(phase, 24);
  for (int side = 0; side < 2; ++side) {
    const Square king = position.kingSquares[side];
    const int rank = side ? king.y : 7 - king.y;
    const int center = min(king.x, 7 - king.x) + min(king.y, 7 - king.y);
    const int shelter = rank == 0 && (king.x == 6 || king.x == 2) ? 35 : -8 * rank;
    const int value = (middleGame * shelter + (24 - middleGame) * center * 8) / 24;
    score += side ? -value : value;
  }
  return position.turn ? -score : score;
}

const int8_t rayDx[] PROGMEM = {1, -1, 0, 0, 1, 1, -1, -1};
const int8_t rayDy[] PROGMEM = {0, 0, 1, -1, 1, -1, 1, -1};
const int8_t knightDx[] PROGMEM = {1, 2, -1, -2, 1, 2, -1, -2};
const int8_t knightDy[] PROGMEM = {2, 1, 2, 1, -2, -1, -2, -1};

int8_t delta(const int8_t *table, uint8_t index) {
  return static_cast<int8_t>(pgm_read_byte(table + index));
}

bool sameMove(Ply a, Ply b) {
  return a.from.x == b.from.x && a.from.y == b.from.y &&
         a.to.x == b.to.x && a.to.y == b.to.y && a.to.promo == b.to.promo;
}

// Stream tactical moves first, then quiet moves; no per-node move array.
class MoveIterator {
 public:
  bool next(Position &position, Ply &move, bool &tactical) {
    if (promotionsLeft) {
      pending.to.promo = --promotionsLeft;
      move = pending;
      tactical = true;
      return true;
    }
    for (; phase < 2; ++phase, source = 0, step = 0) {
      for (; source < 64; ++source, step = 0) {
        const byte x = source % 8;
        const byte y = source / 8;
        const Piece moving = position.board[y][x];
        if (moving == BLANK_SPACE || (moving >= BPAWN) != position.turn) continue;

        const uint8_t type = kind(moving);
        const uint8_t limit = type == PAWN ? 4 : type == KNIGHT ? 8 : type == KING ? 10 :
                              type == QUEEN ? 56 : 28;
        while (step < limit) {
          const uint8_t index = step++;
          int tx = x;
          int ty = y;
          const bool sliding = type == BISHOP || type == ROOK || type == QUEEN;
          if (type == PAWN) {
            const int forward = position.turn ? 1 : -1;
            if (index == 1 && (y != (position.turn ? 1 : 6) ||
                              position.board[y + forward][x] != BLANK_SPACE)) continue;
            ty += forward * (index == 1 ? 2 : 1);
            tx += index == 2 ? -1 : index == 3 ? 1 : 0;
          } else if (type == KNIGHT) {
            tx += delta(knightDx, index);
            ty += delta(knightDy, index);
          } else if (type == KING && index >= 8) {
            tx += index == 8 ? -2 : 2;
          } else {
            const uint8_t direction = sliding ? index / 7 + (type == BISHOP ? 4 : 0) : index;
            const uint8_t distance = sliding ? index % 7 + 1 : 1;
            tx += delta(rayDx, direction) * distance;
            ty += delta(rayDy, direction) * distance;
          }
          const bool inside = tx >= 0 && tx < 8 && ty >= 0 && ty < 8;
          const Piece target = inside ? position.board[ty][tx] : BLANK_SPACE;
          if (sliding && (!inside || target != BLANK_SPACE)) {
            step = (index / 7 + 1) * 7;
          }
          if (!inside || (target != BLANK_SPACE && (target >= BPAWN) == position.turn)) continue;

          const bool promotion = type == PAWN && ty == (position.turn ? 7 : 0);
          tactical = promotion || target != BLANK_SPACE || (type == PAWN && tx != x);
          if (tactical != (phase == 0) || !validMove(x, y, tx, ty, position)) continue;

          move = {{x, y, 0}, {static_cast<byte>(tx), static_cast<byte>(ty), 0}};
          if (promotion) {
            move.to.promo = 3;
            pending = move;
            promotionsLeft = 3;
          }
          return true;
        }
      }
    }
    return false;
  }

 private:
  uint8_t phase = 0;
  uint8_t source = 0;
  uint8_t step = 0;
  uint8_t promotionsLeft = 0;
  Ply pending{};
};

struct Search {
  unsigned long start;
  unsigned long budget;
  bool aborted;

  bool timeUp() {
    if (millis() - start >= budget) aborted = true;
    return aborted;
  }
};

int negamax(Position &position, int depth, uint8_t qDepth, uint8_t ply, int alpha, int beta,
            Search &search) {
  if (search.timeUp()) return 0;

  const bool inCheck = depth == 0 && checkForCheck(position);
  MoveIterator moves;
  Ply move;
  bool tactical;
  bool foundMove = false;
  int best = -INFINITY_SCORE;
  while (moves.next(position, move, tactical)) {
    if (!foundMove) {
      foundMove = true;
      if (position.plyClock >= 100) return 0;
      if (depth == 0) {
        if (qDepth == 0) return evaluate(position);
        if (!inCheck) {
          best = evaluate(position);
          if (best >= beta) return best;
          if (best > alpha) alpha = best;
        }
      }
    }
    if (depth == 0 && !inCheck && !tactical) break;

    Position child = position;
    applyPly(move, child);
    const int score = -negamax(child, depth > 0 ? depth - 1 : 0,
                               depth > 0 ? qDepth : qDepth - 1, ply + 1, -beta, -alpha, search);
    if (search.aborted) return 0;
    if (score > best) best = score;
    if (score > alpha) alpha = score;
    if (alpha >= beta) break;
  }
  if (!foundMove) return checkForCheck(position) ? -MATE_SCORE + ply : 0;
  return best;
}
}

bool engineMove(const Position &position, unsigned long thinkTimeMs, Ply &move) {
  Search search{millis(), thinkTimeMs, false};
  Position root = position;
  MoveIterator initial;
  bool tactical;
  if (!initial.next(root, move, tactical)) return false;

  for (uint8_t depth = 1; depth <= MAX_SEARCH_DEPTH && !search.timeUp(); ++depth) {
    const Ply preferred = move;
    Ply best = preferred;
    Ply candidate = preferred;
    int alpha = -INFINITY_SCORE;
    MoveIterator moves;
    while (true) {
      Position child = root;
      applyPly(candidate, child);
      const int score = -negamax(child, depth - 1, QUIESCENCE_DEPTH, 1,
                                 -INFINITY_SCORE, -alpha, search);
      if (search.aborted) break;
      if (score > alpha) {
        alpha = score;
        best = candidate;
      }
      bool more;
      do {
        more = moves.next(root, candidate, tactical);
      } while (more && sameMove(candidate, preferred));
      if (!more) {
        move = best;
        break;
      }
      if (search.timeUp()) break;
    }
    if (search.aborted || alpha >= MATE_SCORE - MAX_SEARCH_DEPTH) break;
  }
  return true;
}
