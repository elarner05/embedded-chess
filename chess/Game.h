#include <stdint.h>

// File created: Sept 2025

#pragma once
#include <Arduino.h>
#include "Types.h"
#include "Draw.h"
#include "Zobrist.h"


 
// Chess board with initial setup.   To access a square, use the notation:' board[y][x] ', where x,y are the coords of the square.  0<= x,y <=7
constexpr Piece initialBoard[8][8] PROGMEM = {
  {       BROOK,     BKNIGHT,     BBISHOP,      BQUEEN,       BKING,     BBISHOP,     BKNIGHT,       BROOK },
  {       BPAWN,       BPAWN,       BPAWN,       BPAWN,       BPAWN,       BPAWN,       BPAWN,       BPAWN },
  { BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE },
  { BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE },
  { BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE },
  { BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE, BLANK_SPACE },
  {       WPAWN,       WPAWN,       WPAWN,       WPAWN,       WPAWN,       WPAWN,       WPAWN,       WPAWN },
  {       WROOK,     WKNIGHT,     WBISHOP,      WQUEEN,       WKING,     WBISHOP,     WKNIGHT,       WROOK }
};



extern struct GameState game; // Global game state



void initGameState();

bool checkAttemptedPromotion(const struct GameState &game);
void handleMove(struct GameState &game);
bool validMove(int x1, int y1, int x2, int y2, Position &game);
bool hasCastlingRight(const Position &game, bool black, bool kingSide);
bool inBounds(int8_t x, int8_t y);
bool isEnemy(Piece p, bool turn);
bool checkForCheck(const Position &game);
// bool validMoveWithoutCheck(int x1, int y1, int x2, int y2, Ply previousPly, Piece board[8][8]);
void fillBoard(Piece from[8][8]);
struct Square findKing(const Piece board[8][8], const bool turn);
uint8_t countPossibleMoves(Ply selectedPly, GameState &game);
uint8_t countAllPossibleMoves(struct GameState &game);

void resetHashStorage(struct GameState &game);
bool checkForThreeFoldRepetition(const struct GameState &game);
bool checkForCheckmate(struct GameState &game);
bool checkForInsufficientMaterial(const struct GameState &game);
bool check50MoveRule(const struct GameState &game);                  
bool checkForDraw(struct GameState &game);
bool checkForGameOver(struct GameState &game);
void playMove(Ply ply, GameState &game);
void applyPly(Ply ply, Position &game);
void printBoard(Piece board[8][8]);
