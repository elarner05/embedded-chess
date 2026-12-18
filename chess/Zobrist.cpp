
// File created: Oct 2025

#include "Zobrist.h"

// reads the required bitstring from the table
uint64_t readZobristFromProgmem(const uint64_t *ptr) {
  uint64_t value = 0;

  for (int i = 0; i < 8; i++) {
    value |= ((uint64_t)pgm_read_byte_near((const uint8_t*)ptr + i)) << (8 * i);
  }

  return value;
}

// Generates a Zobrist Hash solely for use in three-fold repetition; does not require TT support
uint64_t generateZobristHash(GameState &gameState) {
  uint64_t hash = 0;
  for (int y = 0; y < 8; y++) {
    for (int x = 0; x < 8; x++) {
      Piece p = gameState.board[y][x];
      if (p > BLANK_SPACE) {
        const uint64_t *ptr = &zobristTable[p - 1][y][x];
        hash ^= readZobristFromProgmem(ptr);
      }
    }
  }
  if (gameState.turn) {
    hash ^= readZobristFromProgmem(&zobristTurn);
  }


  uint8_t rights = 0;
  for (int side = 0; side < 2; ++side) {
    for (int wing = 0; wing < 2; ++wing) {
      if (hasCastlingRight(gameState, side, wing)) {
        rights |= 1 << (side * 2 + wing);
      }
    }
  }

  // An en passant target matters only when a legal capture exists.
  const Square last = gameState.previousPly.to;
  const int targetRank = gameState.turn ? 5 : 2;
  const Piece pawn = gameState.turn ? BPAWN : WPAWN;
  if (last.y == (gameState.turn ? 4 : 3) && gameState.board[targetRank][last.x] == BLANK_SPACE) {
    for (int file = last.x - 1; file <= last.x + 1; file += 2) {
      if (file >= 0 && file < 8 && gameState.board[last.y][file] == pawn &&
          validMove(file, last.y, last.x, targetRank, gameState)) {
        rights |= (last.x + 1) << 4;
        break;
      }
    }
  }
  return hash ^ (rights * 0x9E3779B97F4A7C15ULL);
}