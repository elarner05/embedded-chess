
// File created: Sept 2025
// Contains chess game related code

#include <Arduino.h>
#include "Game.h"

struct GameState game = { };

static bool checkForCheckAfterPly(Ply ply, Position &game, bool enPassant = false, bool castle = false);

bool hasCastlingRight(const Position &game, bool black, bool kingSide) {
  const int rank = black ? 0 : 7;
  const int rookFile = kingSide ? 7 : 0;
  return !(black ? game.blackKingHasMoved : game.whiteKingHasMoved) &&
         !game.rookMovementFlags[2 * black + kingSide] &&
         game.board[rank][4] == (black ? BKING : WKING) &&
         game.board[rank][rookFile] == (black ? BROOK : WROOK);
}

// Fills a board array with pieces from the initialBoard, stored in PROGMEM
void fillBoard(Piece from[8][8]) {
  for (int y = 0;y<8;y++) {
    for (int x = 0;x<8;x++) {
      from[y][x] = pgm_read_byte(&initialBoard[y][x]);
    }
  }
}

void initGameState() {
  game.turn = 0;

  fillBoard(game.board);
  // fillBoard(game.hypotheticalBoard);

  struct Ply selectedPly = { { 0, 0, 0 }, { 0, 0, 0 } };  // Coords for both squares for the current half-move
  struct Ply previousPly = { { 0, 0, 0 }, { 0, 0, 0 } };  // Coords for both squares for the last half-move
  game.selectedPly = selectedPly;
  game.previousPly = previousPly;

  //                                  white          black
  //   Rook movement flags         left  right   left  right
  // bool rookMovementFlags[4] = { false, false, false, false };
  for (int i=0; i<4; i++) {
    game.rookMovementFlags[i] = false;
  }

  //            white          |             black

  game.kingSquares[0] = {4,7,0}; game.kingSquares[1] = {4,0,0};

  // King-movement flags, used to check castling validity
  game.whiteKingHasMoved = false;
  game.blackKingHasMoved = false;

  game.plyClock = 0;

  game.selectingPiece = true;     // true for the first press, false for the second press
  game.promotingPiece = false;    // Promotion menu activity indicator
  game.cancelPromotion = false;  // Flag to cancel the promotion menu

  memset(game.lastHashs, 0, sizeof(game.lastHashs)); // sets the 100 position storage to 0
  game.currentPosition = 0;                                  // points to the first position slot

  game.lastHashs[game.currentPosition] = generateZobristHash(game);
  game.currentPosition++;
}

// Check if the move just played was a promotion
bool checkAttemptedPromotion(const struct GameState &game) {
  return (game.board[game.selectedPly.from.y][game.selectedPly.from.x] == WPAWN && game.selectedPly.to.y == 0) || (game.board[game.selectedPly.from.y][game.selectedPly.from.x] == BPAWN && game.selectedPly.to.y == 7);
}

static bool isEnPassant(const Position &game, Ply ply) {
  const Piece moving = game.board[ply.from.y][ply.from.x];
  return (moving == WPAWN || moving == BPAWN) &&
         ply.from.x != ply.to.x && game.board[ply.to.y][ply.to.x] == BLANK_SPACE;
}

static bool isCastling(Piece moving, Ply ply) {
  return (moving == WKING || moving == BKING) && abs(ply.from.x - ply.to.x) == 2;
}

// The handle move logic, which runs after the second square is pressed
void handleMove(struct GameState &game) {
  Color color;

  if (!game.cancelPromotion) {
    const Ply ply = game.selectedPly;
    const Piece moving = game.board[ply.from.y][ply.from.x];
    const bool enPassant = isEnPassant(game, ply);
    const bool castle = isCastling(moving, ply);
    const Ply previousPly = game.previousPly;
    //Check if previously was in check and save location if so
    struct Square prevKingLocation = {0,0,3};
    if (checkForCheck(game)) {
      prevKingLocation = findKing(game.board, game.turn);
    }

    playMove(ply, game);
    if (rotationOn) {
      flipRotation();
    }

    if (enPassant) {
      updateSquare(previousPly.to, game.board);
    }
    if (castle) {
      updateSquare({static_cast<byte>(ply.to.x < ply.from.x ? 0 : 7), ply.from.y, 0}, game.board);
      updateSquare({static_cast<byte>((ply.from.x + ply.to.x) / 2), ply.from.y, 0}, game.board);
    }

    // remove last move just moved colors
    if ((previousPly.from.x + previousPly.from.y) % 2 == 1) {
      color = DARK_BROWN;
    } else {
      color = LIGHT_BROWN;
    }
    tft.fillRect(BOARD_BUFFER + (previousPly.from.x) * SQUARE_SIZE, (previousPly.from.y) * SQUARE_SIZE, SQUARE_SIZE, SQUARE_SIZE, color);
    drawPiece(game.board[previousPly.from.y][previousPly.from.x], previousPly.from.x, previousPly.from.y);
    if ((previousPly.to.x + previousPly.to.y) % 2 == 1) {
      color = DARK_BROWN;
    } else {
      color = LIGHT_BROWN;
    }
    tft.fillRect(BOARD_BUFFER + (previousPly.to.x) * SQUARE_SIZE, (previousPly.to.y) * SQUARE_SIZE, SQUARE_SIZE, SQUARE_SIZE, color);
    drawPiece(game.board[previousPly.to.y][previousPly.to.x], previousPly.to.x, previousPly.to.y);


    // change squares to just moved colors
    tft.fillRect(BOARD_BUFFER + (game.selectedPly.from.x) * SQUARE_SIZE, (game.selectedPly.from.y) * SQUARE_SIZE, SQUARE_SIZE, SQUARE_SIZE, OLIVE);
    drawPiece(game.board[game.selectedPly.from.y][game.selectedPly.from.x], game.selectedPly.from.x, game.selectedPly.from.y);
    tft.fillRect(BOARD_BUFFER + (game.selectedPly.to.x) * SQUARE_SIZE, (game.selectedPly.to.y) * SQUARE_SIZE, SQUARE_SIZE, SQUARE_SIZE, LIGHT_OLIVE);
    drawPiece(game.board[game.selectedPly.to.y][game.selectedPly.to.x], game.selectedPly.to.x, game.selectedPly.to.y);
    
    // Remove any 'check' color from before
    if (prevKingLocation.promo!=3 && !((prevKingLocation.x == game.selectedPly.from.x && prevKingLocation.y == game.selectedPly.from.y) || (prevKingLocation.x == game.selectedPly.to.x && prevKingLocation.y == game.selectedPly.to.y))) {// If it was check and we haven't already changed the square
      updateSquare(prevKingLocation, game.board);
    }
    if (MAX_PLY > notation.currentPlyNumber) {
      notation.moves[notation.currentPlyNumber] = game.selectedPly;notation.currentPlyNumber++;
    }
    if (rotationOn) {
      updateBoard(game.previousPly, game.selectedPly, game.board);
    }
    

    // Add red effect if in 'check'
    if (checkForCheck(game)) {
      struct Square kingLocation = findKing(game.board, game.turn);

      tft.fillRect(BOARD_BUFFER + (kingLocation.x) * SQUARE_SIZE, (kingLocation.y) * SQUARE_SIZE, SQUARE_SIZE, SQUARE_SIZE, RED);
      drawPiece(game.board[kingLocation.y][kingLocation.x], kingLocation.x, kingLocation.y);
    }



  } else {
    if (game.selectedPly.from.x == game.previousPly.to.x && game.selectedPly.from.y == game.previousPly.to.y) {
      color = LIGHT_OLIVE;
    } else if ((game.selectedPly.from.x + game.selectedPly.from.y) % 2 == 1) {
      color = DARK_BROWN;
    } else {
      color = LIGHT_BROWN;
    }
    tft.fillRect(BOARD_BUFFER + (game.selectedPly.from.x) * SQUARE_SIZE, (game.selectedPly.from.y) * SQUARE_SIZE, SQUARE_SIZE, SQUARE_SIZE, color);
    drawPiece(game.board[game.selectedPly.from.y][game.selectedPly.from.x], game.selectedPly.from.x, game.selectedPly.from.y);
    game.cancelPromotion = false;
  }

  if ((notation.notationPaneNo+1)*MAX_LINES_PER_PANE*2<notation.currentPlyNumber) {
    notation.notationPaneNo+=1;
    drawNotation();
  } else {
    updateNotation();
  }

  
}

// Big valid move function, checks all rules (castling, en passent, check, etc)
bool validMove(int x1, int y1, int x2, int y2, Position &game) {
  auto &board = game.board;
  const Ply previousPly = game.previousPly;
  bool enPassant = false;
  bool castle = false;
  if (x1 < 0 || x1 > 7 || y1 < 0 || y1 > 7 || x2 < 0 || x2 > 7 || y2 < 0 || y2 > 7) {
    return false;
  }
  if (!isEnemy(board[y1][x1], !game.turn) ||
      isEnemy(board[y2][x2], !game.turn) || board[y2][x2] == WKING || board[y2][x2] == BKING) {
    return false;
  }

  // check if move is valid normally
  Piece id = board[y1][x1];

  if (id == WPAWN) {
    // The pawn has loads of move rules (e.g. en passant, first square 2 move rule, NO captures forwards...)
    if (((x1 == x2) && y2 + 1 == y1 && board[y1 - 1][x1] == BLANK_SPACE || (y1 == 6 && ((y2 + 2 == y1 && board[y1 - 1][x1] == BLANK_SPACE && board[y1 - 2][x1] == BLANK_SPACE) || y2 + 1 == y1 && board[y1 - 1][x1] == BLANK_SPACE)) && (x1 == x2)) || (abs(x1 - x2) == 1 && y2 + 1 == y1 && board[y2][x2] > WKING)) {
    } else if (
      abs(x1 - x2) == 1 && y2 + 1 == y1 && y1 == 3 && board[y2][x2] == BLANK_SPACE && previousPly.from.y == 1 && previousPly.from.x == x2 && previousPly.to.x == x2 && previousPly.to.y == 3 && board[y1][x2] == BPAWN) {
      enPassant = true;
    } else {
      return false;
    }


  } else if (id == BPAWN) {
    // The pawn has loads of move rules (e.g. en passant, first square 2 move rule, NO captures forwards...)
    if (((x1 == x2) && y2 - 1 == y1 && board[y1 + 1][x1] == BLANK_SPACE || (y1 == 1 && ((y2 - 2 == y1 && board[y1 + 1][x1] == BLANK_SPACE && board[y1 + 2][x1] == BLANK_SPACE) || y2 - 1 == y1 && board[y1 + 1][x1] == BLANK_SPACE)) && (x1 == x2)) || (abs(x1 - x2) == 1 && y2 - 1 == y1 && board[y2][x2] < BPAWN && board[y2][x2] > BLANK_SPACE)) {
    } else if (
      abs(x1 - x2) == 1 && y2 - 1 == y1 && y1 == 4 && board[y2][x2] == BLANK_SPACE && previousPly.from.y == 6 && previousPly.from.x == x2 && previousPly.to.x == x2 && previousPly.to.y == 4 && board[y1][x2] == WPAWN) {
      enPassant = true;
    } else {
      return false;
    }

  } else if (id == WKNIGHT || id == BKNIGHT) {

    // Knights move by changing x or y by positive or negative 1 and 2
    // 8 possibilitites: (x+1, y+2)  (x+2, y+1)  (x-1, y-2)  (x-2, y-1)  (x+1, y-2)  (x-2, y+1)  (x-1, y+2)  (x+2, y-1)
    //               1                              2                              3                              4                              5                              6                              7                              8
    if ((x1 + 1 == x2 && y1 + 2 == y2) || (x1 + 2 == x2 && y1 + 1 == y2) || (x1 - 1 == x2 && y1 - 2 == y2) || (x1 - 2 == x2 && y1 - 1 == y2) || (x1 + 1 == x2 && y1 - 2 == y2) || (x1 - 2 == x2 && y1 + 1 == y2) || (x1 - 1 == x2 && y1 + 2 == y2) || (x1 + 2 == x2 && y1 - 1 == y2)) {
    } else {
      return false;
    }

  } else if (id == WBISHOP || id == BBISHOP) {

    // Bishops move with equal changes in x and y but not passing over any other pieces
    if (abs(x1 - x2) != abs(y1 - y2)) { return false; }
    if (x1 > x2 && y1 > y2) {
      int s;
      int t;
      for (s = x1 - 1, t = y1 - 1; s > x2; s--, t--) {
        if (board[t][s] != BLANK_SPACE) { return false; }
      }
    } else if (x1 < x2 && y1 > y2) {
      int s;
      int t;
      for (s = x1 + 1, t = y1 - 1; s < x2; s++, t--) {
        if (board[t][s] != BLANK_SPACE) { return false; }
      }
    } else if (x1 < x2 && y1 < y2) {
      int s;
      int t;
      for (s = x1 + 1, t = y1 + 1; s < x2; s++, t++) {
        if (board[t][s] != BLANK_SPACE) { return false; }
      }
    } else if (x1 > x2 && y1 < y2) {
      int s;
      int t;
      for (s = x1 - 1, t = y1 + 1; s > x2; s--, t++) {
        if (board[t][s] != BLANK_SPACE) { return false; }
      }
    }

  } else if (id == WROOK || id == BROOK) {

    // Rooks move by changing x or y in any direction but not passing over any other pieces
    if (x2 != x1 && y2 == y1) {  // row
      if (x2 < x1) {
        for (int i = x1 - 1; i > x2; i--) {
          if (board[y1][i] != BLANK_SPACE) { return false; }
        }
      } else {
        for (int i = x1 + 1; i < x2; i++) {
          if (board[y1][i] != BLANK_SPACE) { return false; }
        }
      };
    } else if (x2 == x1 && y2 != y1) {  // column
      if (y2 < y1) {
        for (int i = y1 - 1; i > y2; i--) {
          if (board[i][x1] != BLANK_SPACE) { return false; }
        }
      } else {
        for (int i = y1 + 1; i < y2; i++) {
          if (board[i][x1] != BLANK_SPACE) { return false; }
        }
      };
    } else {
      return false; /* not moved in only x OR y */
    }

  } else if (id == WQUEEN || id == BQUEEN) {

    // Queens move in a combination of the rook && bishop's moves
    if (x2 != x1 && y2 == y1) {  // row
      if (x2 < x1) {
        for (int i = x1 - 1; i > x2; i--) {
          if (board[y1][i] != BLANK_SPACE) { return false; }
        }
      } else {
        for (int i = x1 + 1; i < x2; i++) {
          if (board[y1][i] != BLANK_SPACE) { return false; }
        }
      };
    } else if (x2 == x1 && y2 != y1) {  // column //                       ROOK  MOVE
      if (y2 < y1) {
        for (int i = y1 - 1; i > y2; i--) {
          if (board[i][x1] != BLANK_SPACE) { return false; }
        }
      } else {
        for (int i = y1 + 1; i < y2; i++) {
          if (board[i][x1] != BLANK_SPACE) { return false; }
        }
      };

    } else if (abs(x1 - x2) == abs(y1 - y2)) {
      if (x1 > x2 && y1 > y2) {
        int s;
        int t;
        for (s = x1 - 1, t = y1 - 1; s > x2; s--, t--) {
          if (board[t][s] != BLANK_SPACE) { return false; }
        }
      } else if (x1 < x2 && y1 > y2) {
        int s;
        int t;
        for (s = x1 + 1, t = y1 - 1; s < x2; s++, t--) {
          if (board[t][s] != BLANK_SPACE) { return false; }
        }  // BISHOP  MOVE
      } else if (x1 < x2 && y1 < y2) {
        int s;
        int t;
        for (s = x1 + 1, t = y1 + 1; s < x2; s++, t++) {
          if (board[t][s] != BLANK_SPACE) { return false; }
        }
      } else if (x1 > x2 && y1 < y2) {
        int s;
        int t;
        for (s = x1 - 1, t = y1 + 1; s > x2; s--, t++) {
          if (board[t][s] != BLANK_SPACE) { return false; }
        }
      }

    } else {
      return false; /* not moved in only x OR y */
    }
    //int game.whiteKingHasMoved = false;
    //int game.blackKingHasMoved = false;

  } else if (id == WKING || id == BKING) {
    if (abs(x1 - x2) > 1 || abs(y1 - y2) > 1) {
      const bool kingSide = x2 > x1;
      if (x1 != 4 || y1 != (game.turn ? 0 : 7) || y2 != y1 || abs(x1 - x2) != 2 ||
          !hasCastlingRight(game, game.turn, kingSide)) {
        return false;
      }
      for (int file = kingSide ? 5 : 1; file <= (kingSide ? 6 : 3); ++file) {
        if (board[y1][file] != BLANK_SPACE) {
          return false;
        }
      }
      castle = true;
    }
  }

  // check if king is capturable after move


  if (castle) {
    const Ply transit = {{static_cast<byte>(x1), static_cast<byte>(y1), 0},
                         {static_cast<byte>((x1 + x2) / 2), static_cast<byte>(y1), 0}};
    if (checkForCheck(game) || checkForCheckAfterPly(transit, game)) {
      return false;
    }
  }

  const Ply move = {{static_cast<byte>(x1), static_cast<byte>(y1), 0},
                    {static_cast<byte>(x2), static_cast<byte>(y2), 0}};
  if (checkForCheckAfterPly(move, game, enPassant, castle)) {

    return false;
  }
  // updateHypothetical(board);

  // //memcpy(game.hypotheticalBoard, board, 8);
  // game.hypotheticalBoard[y2][x2] = game.hypotheticalBoard[y1][x1];
  // game.hypotheticalBoard[y1][x1] = BLANK_SPACE;
  // if (game.passantAlert == true) {
  //   game.hypotheticalBoard[previousPly.to.y][previousPly.to.x] = BLANK_SPACE;
  // }



  // int kx = 0;
  // int ky = 0;

  // if (game.hypotheticalBoard[y2][x2] < BPAWN) {

  //   for (int y = 0; y < 8; y++) {
  //     for (int x = 0; x < 8; x++) {

  //       if (game.hypotheticalBoard[y][x] == WKING) {  // locate king
  //         kx = x;
  //         ky = y;
  //       }
  //     }  //                                                             WHITE
  //   }
  //   for (int y = 0; y < 8; y++) {
  //     for (int x = 0; x < 8; x++) {
  //       if (game.hypotheticalBoard[y][x] > WKING) {
  //         if (validMoveWithoutCheck(x, y, kx, ky, previousPly, game.hypotheticalBoard)) {
  //           game.passantAlert = false;
  //           game.castleAlert = false;
  //           return false;
  //         }
  //       }
  //     }
  //   }
  // } else {

  //   for (int y = 0; y < 8; y++) {
  //     for (int x = 0; x < 8; x++) {
  //       if (game.hypotheticalBoard[y][x] == BKING) {  // locate king
  //         kx = x;
  //         ky = y;
  //       }
  //     }  //                                                             BLACK
  //   }
  //   for (int y = 0; y < 8; y++) {
  //     for (int x = 0; x < 8; x++) {
  //       if (game.hypotheticalBoard[y][x] < BKING) {
  //         if (validMoveWithoutCheck(x, y, kx, ky, previousPly, game.hypotheticalBoard)) {
  //           game.passantAlert = false;
  //           game.castleAlert = false;
  //           return false;
  //         }
  //       }
  //     }
  //   }
  // }



  return true;  // return true if all checks say the move could be valid
}

// // Checks if the king is in check and if so, updates the "game.castleAlert" flag as relevant
// bool checkForCheck(struct GameState &game) {
//   updateHypothetical(game.board);
//   int kx = 0;
//   int ky = 0;

//   if (game.turn == 0) {

//     for (int y = 0; y < 8; y++) {
//       for (int x = 0; x < 8; x++) {

//         if (game.hypotheticalBoard[y][x] == WKING) {  // locate king
//           kx = x;
//           ky = y;
//         }
//       }  //                                                             WHITE
//     }
//     for (int y = 0; y < 8; y++) {
//       for (int x = 0; x < 8; x++) {
//         if (game.hypotheticalBoard[y][x] > WKING) {
//           if (validMoveWithoutCheck(x, y, kx, ky, game.previousPly, game.hypotheticalBoard)) {
//             game.castleAlert = false;
//             return true;
//           }
//         }
//       }
//     }
//   } else {

//     for (int y = 0; y < 8; y++) {
//       for (int x = 0; x < 8; x++) {
//         if (game.hypotheticalBoard[y][x] == BKING) {  // locate king
//           kx = x;
//           ky = y;
//         }
//       }  //                                                             BLACK
//     }

//     for (int y = 0; y < 8; y++) {
//       for (int x = 0; x < 8; x++) {
//         if (game.hypotheticalBoard[y][x] < BKING) {
//           if (validMoveWithoutCheck(x, y, kx, ky, game.previousPly, game.hypotheticalBoard)) {
//             game.castleAlert = false;
//             return true;
//           }
//         }
//       }
//     }
//   }
//   return false;
// }

inline bool inBounds(int8_t x, int8_t y) {
  return (x >= 0 && x <= 7 && y >= 0 && y <= 7);
}
inline bool isEnemy(Piece p, bool turn) {
  return (!turn && p > WKING && p != BLANK_SPACE) || (turn && p < BPAWN && p != BLANK_SPACE);
}

bool checkForCheck(const Position &game) {
  int kx, ky;
  if (game.turn) {kx=game.kingSquares[1].x;ky=game.kingSquares[1].y;} else {kx=game.kingSquares[0].x;ky=game.kingSquares[0].y;}
  
  const int dirs[8][2] = {
  {1, 0}, {-1, 0}, {0, 1}, {0, -1},  // rook directions
  {1, 1}, {1, -1}, {-1, 1}, {-1, -1} // bishop directions
  };
  // sliding directions
  for (int d = 0; d < 8; d++) {
    int dx = dirs[d][0], dy = dirs[d][1];
    for (int x = kx + dx, y = ky + dy; inBounds(x, y); x += dx, y += dy) {
      Piece p = game.board[y][x];
      if (p == BLANK_SPACE) continue;

      if (isEnemy(p, game.turn)) {
        if ((d < 4 && (p == WROOK || p == WQUEEN || p == BROOK || p == BQUEEN)) || (d >= 4 && (p == WBISHOP || p == WQUEEN || p == BBISHOP || p == BQUEEN)))
          return true;
      }
      break; // blocked by any piece
    }
  }

  // 2. Knights
  const int knightMoves[8][2] = {
      {1,2},{2,1},{-1,2},{-2,1},{1,-2},{2,-1},{-1,-2},{-2,-1}
  };
  for (auto &m : knightMoves) {
    if (inBounds(kx+m[0], ky+m[1]) && isEnemy(game.board[ky+m[1]][kx+m[0]], game.turn) && (game.board[ky+m[1]][kx+m[0]] == WKNIGHT || game.board[ky+m[1]][kx+m[0]] == BKNIGHT))
      return true;
  }
  // 3. Pawns
  int8_t dir = game.turn ? 1 : -1;
  if (inBounds(kx-1, ky+dir) && isEnemy(game.board[ky+dir][kx-1], game.turn) && (game.board[ky+dir][kx-1] == WPAWN || game.board[ky+dir][kx-1] == BPAWN))
    return true;
  if (inBounds(kx+1, ky+dir) && isEnemy(game.board[ky+dir][kx+1], game.turn) && (game.board[ky+dir][kx+1] == WPAWN || game.board[ky+dir][kx+1] == BPAWN))
    return true;

  // 4. Opponent king (adjacent squares)
  for (int y = ky-1; y <= ky+1; y++)
    for (int x = kx-1; x <= kx+1; x++)
      if (inBounds(x, y) && isEnemy(game.board[y][x], game.turn) && (game.board[y][x] == WKING || game.board[y][x] == BKING))
        return true;

  return false;
}

static bool checkForCheckAfterPly(Ply ply, Position &game, bool enPassant, bool castle) {
  auto &board = game.board;
  const Piece moving = board[ply.from.y][ply.from.x];
  const Piece captured = board[ply.to.y][ply.to.x];
  const Square oldKing = game.kingSquares[game.turn];
  const bool kingMoved = moving == WKING || moving == BKING;
  const int rookFrom = ply.to.x < ply.from.x ? 0 : 7;
  const int rookTo = (ply.from.x + ply.to.x) / 2;
  Piece specialPiece = BLANK_SPACE;

  if (enPassant) {
    specialPiece = board[ply.from.y][ply.to.x];
    board[ply.from.y][ply.to.x] = BLANK_SPACE;
  } else if (castle) {
    specialPiece = board[ply.from.y][rookFrom];
    board[ply.from.y][rookTo] = specialPiece;
    board[ply.from.y][rookFrom] = BLANK_SPACE;
  }
  if (kingMoved) {
    game.kingSquares[game.turn] = ply.to;
  }
  board[ply.to.y][ply.to.x] = moving;
  board[ply.from.y][ply.from.x] = BLANK_SPACE;

  const bool inCheck = checkForCheck(game);

  board[ply.from.y][ply.from.x] = moving;
  board[ply.to.y][ply.to.x] = captured;
  if (kingMoved) {
    game.kingSquares[game.turn] = oldKing;
  }
  if (enPassant) {
    board[ply.from.y][ply.to.x] = specialPiece;
  } else if (castle) {
    board[ply.from.y][rookFrom] = specialPiece;
    board[ply.from.y][rookTo] = BLANK_SPACE;
  }
  return inCheck;
}

// // Checks if the move is valid, without checking if the king is in "check"
// bool validMoveWithoutCheck(int x1, int y1, int x2, int y2, Ply previousPly, Piece board[8][8]) {  //                             VALIDATE                    MOVE
//   //                                            ^ en passant ^
//   // Initial checks                   |--------------------------------(WHITE)-------------------------------------|      |---------------------------(BLACK)------------------------------|
//   // |-check if first space blank-|   |->                                                                   <-(check if own capture)->                                                   <-|
//   //   check if first space blank                                                                      check if own capture
//   if (board[y1][x1] == BLANK_SPACE || (board[y1][x1] < BPAWN && board[y2][x2] < BPAWN && board[y2][x2] > BLANK_SPACE) || (board[y1][x1] > WKING && board[y2][x2] > WKING)) { return false; }

//   // check if move is valid normally
//   Piece id = board[y1][x1];

//   if (id == WPAWN) {
//     // The pawn has loads of move rules (e.g. en passant, first square 2 move rule, NO captures forwards...)
//     if (((x1 == x2) && y2 + 1 == y1 && board[y1 - 1][x1] == BLANK_SPACE || (y1 == 6 && ((y2 + 2 == y1 && board[y1 - 1][x1] == BLANK_SPACE && board[y1 - 2][x1] == BLANK_SPACE) || y2 + 1 == y1 && board[y1 - 1][x1] == BLANK_SPACE)) && (x1 == x2)) || (abs(x1 - x2) == 1 && y2 + 1 == y1 && board[y2][x2] > WKING)) {
//     } else if (
//       abs(x1 - x2) == 1 && y2 + 1 == y1 && y1 == 3 /*&& board[y2+1][x2] > WKING*/ && previousPly.from.y == 1 && previousPly.to.x == x2 && previousPly.to.y == 3 && board[previousPly.to.y][previousPly.to.x] == BPAWN) {
//       game.passantAlert = true;
//     } else {
//       return false;
//     }


//   } else if (id == BPAWN) {
//     // The pawn has loads of move rules (e.g. en passant, first square 2 move rule, NO captures forwards...)
//     if (((x1 == x2) && y2 - 1 == y1 && board[y1 + 1][x1] == BLANK_SPACE || (y1 == 1 && ((y2 - 2 == y1 && board[y1 + 1][x1] == BLANK_SPACE && board[y1 + 2][x1] == BLANK_SPACE) || y2 - 1 == y1 && board[y1 + 1][x1] == BLANK_SPACE)) && (x1 == x2)) || (abs(x1 - x2) == 1 && y2 - 1 == y1 && board[y2][x2] < BPAWN && board[y2][x2] > BLANK_SPACE)) {
//     } else if (
//       abs(x1 - x2) == 1 && y2 - 1 == y1 && y1 == 4 && previousPly.from.y == 6 && previousPly.to.x == x2 && previousPly.to.y == 4 && board[previousPly.to.y][previousPly.to.x] == WPAWN) {
//       game.passantAlert = true;
//     } else {
//       return false;
//     }

//   } else if (id == WKNIGHT || id == BKNIGHT) {

//     // Knights move by changing x or y by positive or negative 1 and 2
//     // 8 possibilitites: (x+1, y+2)  (x+2, y+1)  (x-1, y-2)  (x-2, y-1)  (x+1, y-2)  (x-2, y+1)  (x-1, y+2)  (x+2, y-1)
//     //               1                              2                              3                              4                              5                              6                              7                              8
//     if ((x1 + 1 == x2 && y1 + 2 == y2) || (x1 + 2 == x2 && y1 + 1 == y2) || (x1 - 1 == x2 && y1 - 2 == y2) || (x1 - 2 == x2 && y1 - 1 == y2) || (x1 + 1 == x2 && y1 - 2 == y2) || (x1 - 2 == x2 && y1 + 1 == y2) || (x1 - 1 == x2 && y1 + 2 == y2) || (x1 + 2 == x2 && y1 - 1 == y2)) {
//     } else {
//       return false;
//     }

//   } else if (id == WBISHOP || id == BBISHOP) {

//     // Bishops move with equal changes in x and y but not passing over any other pieces
//     if (abs(x1 - x2) != abs(y1 - y2)) { return false; }
//     if (x1 > x2 && y1 > y2) {
//       int s;
//       int t;
//       for (s = x1 - 1, t = y1 - 1; s > x2; s--, t--) {
//         if (board[t][s] != BLANK_SPACE) { return false; }
//       }
//     } else if (x1 < x2 && y1 > y2) {
//       int s;
//       int t;
//       for (s = x1 + 1, t = y1 - 1; s < x2; s++, t--) {
//         if (board[t][s] != BLANK_SPACE) { return false; }
//       }
//     } else if (x1 < x2 && y1 < y2) {
//       int s;
//       int t;
//       for (s = x1 + 1, t = y1 + 1; s < x2; s++, t++) {
//         if (board[t][s] != BLANK_SPACE) { return false; }
//       }
//     } else if (x1 > x2 && y1 < y2) {
//       int s;
//       int t;
//       for (s = x1 - 1, t = y1 + 1; s > x2; s--, t++) {
//         if (board[t][s] != BLANK_SPACE) { return false; }
//       }
//     }

//   } else if (id == WROOK || id == BROOK) {

//     // Rooks move by changing x or y in any direction but not passing over any other pieces
//     if (x2 != x1 && y2 == y1) {  // row
//       if (x2 < x1) {
//         for (int i = x1 - 1; i > x2; i--) {
//           if (board[y1][i] != BLANK_SPACE) { return false; }
//         }
//       } else {
//         for (int i = x1 + 1; i < x2; i++) {
//           if (board[y1][i] != BLANK_SPACE) { return false; }
//         }
//       };
//     } else if (x2 == x1 && y2 != y1) {  // column
//       if (y2 < y1) {
//         for (int i = y1 - 1; i > y2; i--) {
//           if (board[i][x1] != BLANK_SPACE) { return false; }
//         }
//       } else {
//         for (int i = y1 + 1; i < y2; i++) {
//           if (board[i][x1] != BLANK_SPACE) { return false; }
//         }
//       };
//     } else {
//       return false; /* not moved in only x OR y */
//     }

//   } else if (id == WQUEEN || id == BQUEEN) {

//     // Queens move in a combination of the rook and bishop's moves
//     if (x2 != x1 && y2 == y1) {  // row
//       if (x2 < x1) {
//         for (int i = x1 - 1; i > x2; i--) {
//           if (board[y1][i] != BLANK_SPACE) { return false; }
//         }
//       } else {
//         for (int i = x1 + 1; i < x2; i++) {
//           if (board[y1][i] != BLANK_SPACE) { return false; }
//         }
//       };
//     } else if (x2 == x1 && y2 != y1) {  // column //                       ROOK  MOVE
//       if (y2 < y1) {
//         for (int i = y1 - 1; i > y2; i--) {
//           if (board[i][x1] != BLANK_SPACE) { return false; }
//         }
//       } else {
//         for (int i = y1 + 1; i < y2; i++) {
//           if (board[i][x1] != BLANK_SPACE) { return false; }
//         }
//       };

//     } else if (abs(x1 - x2) == abs(y1 - y2)) {
//       if (x1 > x2 && y1 > y2) {
//         int s;
//         int t;
//         for (s = x1 - 1, t = y1 - 1; s > x2; s--, t--) {
//           if (board[t][s] != BLANK_SPACE) { return false; }
//         }
//       } else if (x1 < x2 && y1 > y2) {
//         int s;
//         int t;
//         for (s = x1 + 1, t = y1 - 1; s < x2; s++, t--) {
//           if (board[t][s] != BLANK_SPACE) { return false; }
//         }  // BISHOP  MOVE
//       } else if (x1 < x2 && y1 < y2) {
//         int s;
//         int t;
//         for (s = x1 + 1, t = y1 + 1; s < x2; s++, t++) {
//           if (board[t][s] != BLANK_SPACE) { return false; }
//         }
//       } else if (x1 > x2 && y1 < y2) {
//         int s;
//         int t;
//         for (s = x1 - 1, t = y1 + 1; s > x2; s--, t++) {
//           if (board[t][s] != BLANK_SPACE) { return false; }
//         }
//       }

//     } else {
//       return false; /* not moved in only x OR y */
//     }


//   } else if (id == WKING || id == BKING) {
//     // The king can move a maximum of one in any direction
//     if (abs(x1 - x2) > 1 || abs(y1 - y2) > 1) { return false; }
//   }

//   // check if king is capturable after move

//   return true;  // return true if all checks say the move could be valid
// }

// Updates a copy of the chess board
// void updateHypothetical(Piece from[8][8]) {
//   for (int y = 0; y < 8; y++) {
//     for (int x = 0; x < 8; x++) {
//       game.hypotheticalBoard[y][x] = from[y][x];
//     }
//   }
// }

// Finds the king on the given board
struct Square findKing(const Piece board[8][8], const bool turn) {
  uint8_t king = (turn == 0) ? WKING : BKING;  // Set the king's piece based on the turn
  for (uint8_t y = 0; y < 8; y++) {
    for (uint8_t x = 0; x < 8; x++) {
      if (board[y][x] == king) {
        struct Square kingLocation = {x, y, 0};
        return kingLocation;  // Return early once the king is found
      }
    }
  }
  struct Square exceptionCase = {0, 0, 3};
  return exceptionCase; // returns a default square if no king is found; IS NEVER USED
}



// Counts all the possible moves the selected piece can move
uint8_t countPossibleMoves(Ply selectedPly, GameState &game) {
  uint8_t numberOfMoves = 0;

  for (int y = 0; y < 8; y++) {
    for (int x = 0; x < 8; x++) {
      if (validMove(selectedPly.from.x, selectedPly.from.y, x, y, game)) {
        numberOfMoves++;
      }
    }
  }
  return numberOfMoves;
}

// Counts all the possible moves all pieces can play
uint8_t countAllPossibleMoves(struct GameState &game) {
  uint8_t numberOfMoves = 0;

  for (int y1 = 0;y1<8;y1++) {
    for (int x1 = 0;x1<8;x1++) {
      if (( game.turn == 0 && (game.board[y1][x1] > WKING || game.board[y1][x1] == BLANK_SPACE) ) || ( game.turn == 1 && game.board[y1][x1] < BPAWN)) {
        continue;
      }

      for (int y2 = 0; y2 < 8; y2++) {
        for (int x2 = 0; x2 < 8; x2++) {
          if (validMove(x1, y1, x2, y2, game)) {
            numberOfMoves++;
          }
        }
      }
    }
  }
  return numberOfMoves;
}

// Resets the position storage for the gamestate instance
void resetHashStorage(struct GameState &gameState) {
  memset(gameState.lastHashs, 0, sizeof(gameState.lastHashs)); // sets the 100 position storage to 0
  gameState.currentPosition = 0;                                  // points to the first position slot
}

// Checks whether the current position has occurred three times.
bool checkForThreeFoldRepetition(const struct GameState &gameState) {
  if (gameState.currentPosition < 3) {
    return false;
  }
  const uint64_t current = gameState.lastHashs[gameState.currentPosition - 1];
  int occurrences = 1;
  for (int i = 0; i < gameState.currentPosition - 1; ++i) {
    if (gameState.lastHashs[i] == current && ++occurrences == 3) {
      return true;
    }
  }

  return false; // return false if no repetition found
}

// Test the board for checkmate, draw, and both
bool checkForCheckmate(struct GameState &game) {

  if (countAllPossibleMoves(game) == 0 && checkForCheck(game)) {
    return true;
  }
  return false;
}
// Check for insufficient material by FIDE regulation
bool checkForInsufficientMaterial(const struct GameState &game) {
  bool whiteKnight = false;
  bool blackKnight = false;
  bool whiteBishop = false;
  bool blackBishop = false;
  bool whiteSquareWhiteBishop = false;
  bool whiteSquareBlackBishop = false;

  for (int r = 0; r < 8; r++) {
    for (int c =  0; c < 8; c++) {
      Piece p = game.board[r][c];

      switch (p) {
        case WPAWN:
        case WROOK:
        case WQUEEN:
        case BPAWN:
        case BROOK:
        case BQUEEN:
          return false;
        case WKNIGHT:
          if (whiteKnight) {
            return false;
          }
          whiteKnight = true;
          break;
        case BKNIGHT:
          if (blackKnight) {
            return false;
          }
          blackKnight = true;
          break;
        case WBISHOP:
          if(whiteBishop) {
            return false;
          }
          whiteBishop = true;
          whiteSquareWhiteBishop = static_cast<bool>((r + c) % 2);
          break;
        case BBISHOP:
          if (blackBishop) {
            return false;
          }
          blackBishop = true;
          whiteSquareBlackBishop = static_cast<bool>((r + c) % 2);
          break;
        default: break;
      }
    }
  }

  // Case 1: Only kings
  // None of the flags are set to true

  // Case 2: King + minor piece vs King
  // Only one of the four flags are true

  // -> count the number of flags set, count=0 is case 1, count=1 is case 2
  uint8_t count = (whiteKnight ? 1 : 0) + (blackKnight ? 1 : 0) + (whiteBishop ? 1 : 0) + (blackBishop ? 1 : 0);
  if (count <= 1) {
    return true;
  }

  // Case 3: King + Bishop vs King + Bishop (same color bishops)    |              same color check                  |
  if (whiteBishop && blackBishop && !whiteKnight && !blackKnight && (whiteSquareWhiteBishop == whiteSquareBlackBishop)) {
    return true;
  }
  
  return false;
}
bool check50MoveRule(const struct GameState &game) {
  if (game.plyClock >= 100) {
    return true;
  }
  return false;
}
bool checkForDraw(struct GameState &game) {
  if (countAllPossibleMoves(game) == 0) {
    return !checkForCheck(game);
  } 

  if (checkForInsufficientMaterial(game)) {
    return true;
  }

  if (check50MoveRule(game)) {
    return true;
  }

  if (checkForThreeFoldRepetition(game)) {
    return true;
  }
  
  return false;
}
bool checkForGameOver(struct GameState &game) {
  if (checkForDraw(game) || checkForCheckmate(game)) {
    return true;
  }
  return false;
}


static void revokeRookRight(Position &game, Piece piece, Square square) {
  if (square.x != 0 && square.x != 7) {
    return;
  }
  if (piece == WROOK && square.y == 7) {
    game.rookMovementFlags[square.x == 7] = true;
  } else if (piece == BROOK && square.y == 0) {
    game.rookMovementFlags[2 + (square.x == 7)] = true;
  }
}

// Applies a validated move without changing repetition history or UI state.
void applyPly(Ply ply, Position &game) {
  auto &board = game.board;
  const Piece moving = board[ply.from.y][ply.from.x];
  const Piece captured = board[ply.to.y][ply.to.x];
  const bool pawnMoved = moving == WPAWN || moving == BPAWN;
  const bool enPassant = isEnPassant(game, ply);
  revokeRookRight(game, moving, ply.from);
  revokeRookRight(game, captured, ply.to);
  if (moving == WKING) {
    game.whiteKingHasMoved = true;
    game.kingSquares[0] = ply.to;
  } else if (moving == BKING) {
    game.blackKingHasMoved = true;
    game.kingSquares[1] = ply.to;
  }

  if (pawnMoved || captured != BLANK_SPACE) {
    game.plyClock = 0;
  } else {
    game.plyClock++;
  }

  Piece placed = moving;
  if ((moving == WPAWN && ply.to.y == 0) || (moving == BPAWN && ply.to.y == 7)) {
    placed = static_cast<Piece>((moving == WPAWN ? WKNIGHT : BKNIGHT) + ply.to.promo);
  }
  board[ply.to.y][ply.to.x] = placed;
  board[ply.from.y][ply.from.x] = BLANK_SPACE;
  if (enPassant) {
    board[ply.from.y][ply.to.x] = BLANK_SPACE;
  } else if (isCastling(moving, ply)) {
    const int rookFrom = ply.to.x < ply.from.x ? 0 : 7;
    const int rookTo = (ply.from.x + ply.to.x) / 2;
    board[ply.from.y][rookTo] = board[ply.from.y][rookFrom];
    board[ply.from.y][rookFrom] = BLANK_SPACE;
  }

  game.previousPly = ply;
  game.turn = !game.turn;
}

void playMove(Ply ply, GameState &game) {
  applyPly(ply, game);
  if (game.plyClock == 0) {
    resetHashStorage(game);
  }
  if (game.currentPosition < REPETITION_HISTORY_SIZE) {
    game.lastHashs[game.currentPosition++] = generateZobristHash(game);
  }
}

// Displays the board on the serial monitor for easy debugging
void printBoard(Piece board[8][8]) {
  for (int y=0;y<8;y++) {
    for (int x=0;x<8;x++) {
      Serial.print(board[y][x]);
      Serial.print(" ");
    }
    Serial.println();
  }
}
