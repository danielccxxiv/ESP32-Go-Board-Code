#include <Adafruit_NeoPixel.h>

#define LED_PIN 4
#define NUM_LEDS 600
#define BOARD_SIZE 19
#define LEDS_PER_ROW 19

Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);

int board[BOARD_SIZE][BOARD_SIZE];
int lastBoard[BOARD_SIZE][BOARD_SIZE];
bool playerTurn = true; // true = player 1 (red), false = player 2 (green, random)

// ===== LED INDEX =====
int ledIndex(int row, int col) {
  int base = row * LEDS_PER_ROW;
  if (row % 2 == 0) {
    return base + col;
  } else {
    return base + (BOARD_SIZE - 1 - col);
  }
}

// ===== DISPLAY =====
void updateDisplay() {
  strip.clear();
  for (int r = 0; r < BOARD_SIZE; r++) {
    for (int c = 0; c < BOARD_SIZE; c++) {
      int idx = ledIndex(r, c);
      if (board[r][c] == 1) {
        strip.setPixelColor(idx, strip.Color(255, 0, 0));   // player 1 - red
      } else if (board[r][c] == 2) {
        strip.setPixelColor(idx, strip.Color(0, 255, 0));   // player 2 - green
      } else {
        strip.setPixelColor(idx, strip.Color(0, 0, 255));   // empty - blue
      }
    }
  }
  strip.show();
}

// ===== BOARD UTILS =====
void copyBoard(int src[BOARD_SIZE][BOARD_SIZE], int dst[BOARD_SIZE][BOARD_SIZE]) {
  for (int r = 0; r < BOARD_SIZE; r++)
    for (int c = 0; c < BOARD_SIZE; c++)
      dst[r][c] = src[r][c];
}

bool boardsEqual(int a[BOARD_SIZE][BOARD_SIZE], int b[BOARD_SIZE][BOARD_SIZE]) {
  for (int r = 0; r < BOARD_SIZE; r++)
    for (int c = 0; c < BOARD_SIZE; c++)
      if (a[r][c] != b[r][c]) return false;
  return true;
}

// ===== FLOOD FILL =====
bool visited[BOARD_SIZE][BOARD_SIZE];

int countLiberties(int row, int col, int color) {
  if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) return 0;
  if (visited[row][col]) return 0;
  if (board[row][col] == 0) return 1;
  if (board[row][col] != color) return 0;
  visited[row][col] = true;
  return countLiberties(row-1, col, color) +
         countLiberties(row+1, col, color) +
         countLiberties(row, col-1, color) +
         countLiberties(row, col+1, color);
}

void removeGroup(int row, int col, int color) {
  if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) return;
  if (board[row][col] != color) return;
  board[row][col] = 0;
  removeGroup(row-1, col, color);
  removeGroup(row+1, col, color);
  removeGroup(row, col-1, color);
  removeGroup(row, col+1, color);
}

void checkCaptures(int row, int col, int opponent) {
  int dr[] = {-1, 1, 0, 0};
  int dc[] = {0, 0, -1, 1};
  for (int d = 0; d < 4; d++) {
    int nr = row + dr[d];
    int nc = col + dc[d];
    if (nr < 0 || nr >= BOARD_SIZE || nc < 0 || nc >= BOARD_SIZE) continue;
    if (board[nr][nc] == opponent) {
      memset(visited, false, sizeof(visited));
      if (countLiberties(nr, nc, opponent) == 0) {
        removeGroup(nr, nc, opponent);
      }
    }
  }
}

// ===== VALIDATE AND PLACE =====
bool isValidMove(int row, int col, int color, int opponent) {
  if (board[row][col] != 0) return false;

  int tempBoard[BOARD_SIZE][BOARD_SIZE];
  copyBoard(board, tempBoard);

  board[row][col] = color;
  checkCaptures(row, col, opponent);

  // Ko check
  if (boardsEqual(board, lastBoard)) {
    copyBoard(tempBoard, board);
    return false;
  }

  // Suicide check
  memset(visited, false, sizeof(visited));
  if (countLiberties(row, col, color) == 0) {
    copyBoard(tempBoard, board);
    return false;
  }

  copyBoard(tempBoard, board);
  return true;
}

bool placeMove(int row, int col, int color) {
  int opponent = (color == 1) ? 2 : 1;

  int tempBoard[BOARD_SIZE][BOARD_SIZE];
  copyBoard(board, tempBoard);

  board[row][col] = color;
  checkCaptures(row, col, opponent);

  if (boardsEqual(board, lastBoard)) {
    Serial.println("Ko rule violation");
    copyBoard(tempBoard, board);
    return false;
  }

  memset(visited, false, sizeof(visited));
  if (countLiberties(row, col, color) == 0) {
    Serial.println("Suicide move not allowed");
    copyBoard(tempBoard, board);
    return false;
  }

  copyBoard(tempBoard, lastBoard);
  return true;
}

// ===== RANDOM MOVE FOR PLAYER 2 =====
void randomMove() {
  // Build list of valid moves
  int validRows[BOARD_SIZE * BOARD_SIZE];
  int validCols[BOARD_SIZE * BOARD_SIZE];
  int count = 0;

  for (int r = 0; r < BOARD_SIZE; r++) {
    for (int c = 0; c < BOARD_SIZE; c++) {
      if (isValidMove(r, c, 2, 1)) {
        validRows[count] = r;
        validCols[count] = c;
        count++;
      }
    }
  }

  if (count == 0) {
    Serial.println("Player 2 passes (no valid moves)");
    return;
  }

  int choice = random(count);
  int row = validRows[choice];
  int col = validCols[choice];

  placeMove(row, col, 2);
  updateDisplay();

  // Convert back to notation for display
  char colChar = 'A' + col;
  if (colChar >= 'I') colChar++;
  Serial.print("Player 2 played at ");
  Serial.print(colChar);
  Serial.println(row + 1);
  Serial.println("Your turn (Player 1 - Red). Format: A1 to T19");
}

// ===== PARSE PLAYER 1 INPUT =====
bool parseInput(String input, int &row, int &col) {
  input.trim();
  input.toUpperCase();

  if (input == "PASS") {
    row = -1; col = -1;
    return true;
  }

  if (input.length() < 2) return false;

  char colChar = input.charAt(0);
  if (colChar >= 'I') colChar--;
  col = colChar - 'A';
  row = input.substring(1).toInt() - 1;

  if (col < 0 || col >= BOARD_SIZE || row < 0 || row >= BOARD_SIZE) return false;
  return true;
}

// ===== SETUP =====
void setup() {
  Serial.begin(115200);
  randomSeed(analogRead(0));
  strip.begin();
  memset(board, 0, sizeof(board));
  memset(lastBoard, 0, sizeof(lastBoard));
  updateDisplay();
  Serial.println("Go board ready. You are Player 1 (Red).");
  Serial.println("Player 2 (Green) moves randomly.");
  Serial.println("Format: A1 to T19, or PASS");
  Serial.println("Your turn.");
}

// ===== LOOP =====
void loop() {
  if (playerTurn && Serial.available()) {
    String input = Serial.readStringUntil('\n');
    input.trim();
    if (input.length() == 0) return;

    int row, col;
    if (!parseInput(input, row, col)) {
      Serial.println("Invalid input. Format: A1 to T19, or PASS");
      return;
    }

    if (row == -1) {
      Serial.println("Player 1 passes");
      playerTurn = false;
      delay(500);
      randomMove();
      playerTurn = true;
      return;
    }

    if (board[row][col] != 0) {
      Serial.println("Intersection occupied");
      return;
    }

    if (placeMove(row, col, 1)) {
      updateDisplay();
      Serial.print("Player 1 played at ");
      Serial.println(input);
      playerTurn = false;
      delay(500);
      randomMove();
      playerTurn = true;
    }
  }
}
