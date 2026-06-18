#include <Adafruit_NeoPixel.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <BluetoothSerial.h>

#define LED_PIN 4
#define NUM_LEDS 600
#define BOARD_SIZE 19
#define LEDS_PER_ROW 19
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);
Adafruit_SSD1306 display1(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
Adafruit_SSD1306 display2(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire1, -1);
BluetoothSerial SerialBT;

int board[BOARD_SIZE][BOARD_SIZE];
int lastBoard[BOARD_SIZE][BOARD_SIZE];
int score1 = 0;
int score2 = 0;
bool playerTurn = true; // true = player 1 (phone), false = player 2 (random)
bool gameOver = false;
int consecutivePasses = 0;

// ===== LED INDEX =====
int ledIndex(int row, int col) {
  int base = row * LEDS_PER_ROW;
  if (row % 2 == 0) {
    return base + col;
  } else {
    return base + (BOARD_SIZE - 1 - col);
  }
}

// ===== BROADCAST =====
void broadcast(String msg) {
  Serial.println(msg);
  SerialBT.println(msg);
}

// ===== DISPLAY LEDs =====
void updateDisplay() {
  strip.clear();
  for (int r = 0; r < BOARD_SIZE; r++) {
    for (int c = 0; c < BOARD_SIZE; c++) {
      int idx = ledIndex(r, c);
      if (board[r][c] == 1) {
        strip.setPixelColor(idx, strip.Color(255, 0, 0));
      } else if (board[r][c] == 2) {
        strip.setPixelColor(idx, strip.Color(0, 255, 0));
      } else {
        strip.setPixelColor(idx, strip.Color(0, 0, 255));
      }
    }
  }
  strip.show();
}

// ===== UPDATE OLEDs =====
void updateScores() {
  display1.clearDisplay();
  display1.setRotation(2);
  display1.setTextSize(2);
  display1.setTextColor(WHITE);
  display1.setCursor(0, 0);
  display1.println("Player 1");
  display1.setTextSize(3);
  display1.setCursor(40, 30);
  display1.println(score1);
  display1.display();

  display2.clearDisplay();
  display2.setRotation(2);
  display2.setTextSize(2);
  display2.setTextColor(WHITE);
  display2.setCursor(0, 0);
  display2.println("Player 2");
  display2.setTextSize(3);
  display2.setCursor(40, 30);
  display2.println(score2);
  display2.display();
}

// ===== SHOW WINNER =====
void showWinner() {
  String winner;
  if (score1 > score2) winner = "P1 Wins!";
  else if (score2 > score1) winner = "P2 Wins!";
  else winner = "Draw!";

  broadcast("Game over!");
  broadcast("Player 1: " + String(score1));
  broadcast("Player 2: " + String(score2));
  broadcast(winner);

  display1.clearDisplay();
  display1.setRotation(2);
  display1.setTextSize(2);
  display1.setTextColor(WHITE);
  display1.setCursor(0, 0);
  display1.println("Game Over");
  display1.setTextSize(1);
  display1.setCursor(0, 24);
  display1.print("P1: "); display1.println(score1);
  display1.print("P2: "); display1.println(score2);
  display1.setTextSize(2);
  display1.setCursor(0, 48);
  display1.println(winner);
  display1.display();

  display2.clearDisplay();
  display2.setRotation(2);
  display2.setTextSize(2);
  display2.setTextColor(WHITE);
  display2.setCursor(0, 0);
  display2.println("Game Over");
  display2.setTextSize(1);
  display2.setCursor(0, 24);
  display2.print("P1: "); display2.println(score1);
  display2.print("P2: "); display2.println(score2);
  display2.setTextSize(2);
  display2.setCursor(0, 48);
  display2.println(winner);
  display2.display();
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

int countGroupSize(int row, int col, int color) {
  if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) return 0;
  if (visited[row][col]) return 0;
  if (board[row][col] != color) return 0;
  visited[row][col] = true;
  return 1 +
    countGroupSize(row-1, col, color) +
    countGroupSize(row+1, col, color) +
    countGroupSize(row, col-1, color) +
    countGroupSize(row, col+1, color);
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

// ===== CHECK CAPTURES =====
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
        memset(visited, false, sizeof(visited));
        int captured = countGroupSize(nr, nc, opponent);
        if (opponent == 1) score2 += captured;
        else score1 += captured;
        removeGroup(nr, nc, opponent);
      }
    }
  }
}

// ===== VALIDATE MOVE =====
bool isValidMove(int row, int col, int color) {
  if (board[row][col] != 0) return false;
  int opponent = (color == 1) ? 2 : 1;

  int tempBoard[BOARD_SIZE][BOARD_SIZE];
  copyBoard(board, tempBoard);
  int tempScore1 = score1;
  int tempScore2 = score2;

  board[row][col] = color;
  checkCaptures(row, col, opponent);

  bool ko = boardsEqual(board, lastBoard);

  memset(visited, false, sizeof(visited));
  bool suicide = (countLiberties(row, col, color) == 0);

  copyBoard(tempBoard, board);
  score1 = tempScore1;
  score2 = tempScore2;
  return !ko && !suicide;
}

// ===== PLACE MOVE =====
bool placeMove(int row, int col, int color) {
  int opponent = (color == 1) ? 2 : 1;

  int tempBoard[BOARD_SIZE][BOARD_SIZE];
  copyBoard(board, tempBoard);
  int tempScore1 = score1;
  int tempScore2 = score2;

  board[row][col] = color;
  checkCaptures(row, col, opponent);

  if (boardsEqual(board, lastBoard)) {
    copyBoard(tempBoard, board);
    score1 = tempScore1;
    score2 = tempScore2;
    return false;
  }

  memset(visited, false, sizeof(visited));
  if (countLiberties(row, col, color) == 0) {
    copyBoard(tempBoard, board);
    score1 = tempScore1;
    score2 = tempScore2;
    return false;
  }

  copyBoard(tempBoard, lastBoard);
  return true;
}

// ===== PARSE INPUT =====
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

// ===== RANDOM MOVE =====
bool randomMove(int color) {
  int indices[BOARD_SIZE * BOARD_SIZE];
  for (int i = 0; i < BOARD_SIZE * BOARD_SIZE; i++) indices[i] = i;
  for (int i = BOARD_SIZE * BOARD_SIZE - 1; i > 0; i--) {
    int j = random(i + 1);
    int tmp = indices[i]; indices[i] = indices[j]; indices[j] = tmp;
  }

  for (int k = 0; k < BOARD_SIZE * BOARD_SIZE; k++) {
    int r = indices[k] / BOARD_SIZE;
    int c = indices[k] % BOARD_SIZE;
    if (isValidMove(r, c, color)) {
      placeMove(r, c, color);
      char colChar = 'A' + c;
      if (colChar >= 'I') colChar++;
      broadcast("Player 2 (random) played at " + String(colChar) + String(r + 1));
      consecutivePasses = 0;
      return true;
    }
  }

  broadcast("Player 2 passes");
  consecutivePasses++;
  return false;
}

// ===== SETUP =====
void setup() {
  Serial.begin(115200);
  SerialBT.begin("GoBoard");

  Wire.begin(21, 22);
  Wire1.begin(19, 18);

  display1.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display2.begin(SSD1306_SWITCHCAPVCC, 0x3C);

  strip.begin();
  randomSeed(analogRead(0));

  memset(board, 0, sizeof(board));
  memset(lastBoard, 0, sizeof(lastBoard));

  updateDisplay();
  updateScores();

  broadcast("GoBoard ready! You are Player 1 (Red).");
  broadcast("Format: A1 to T19, or PASS");
  broadcast("Your turn.");
}

// ===== LOOP =====
void loop() {
  if (gameOver) return;

  // Player 1 — phone or serial input
  if (playerTurn) {
    String input = "";
    if (SerialBT.available()) {
      input = SerialBT.readStringUntil('\n');
    } else if (Serial.available()) {
      input = Serial.readStringUntil('\n');
    } else {
      return; // wait for input
    }

    input.trim();
    if (input.length() == 0) return;

    int row, col;
    if (!parseInput(input, row, col)) {
      broadcast("Invalid input. Format: A1 to T19, or PASS");
      return;
    }

    if (row == -1) {
      broadcast("Player 1 passes");
      consecutivePasses++;
      playerTurn = false;
    } else if (!isValidMove(row, col, 1)) {
      broadcast("Invalid move");
      return;
    } else if (placeMove(row, col, 1)) {
      broadcast("Player 1 played at " + input);
      consecutivePasses = 0;
      updateDisplay();
      updateScores();
      playerTurn = false;
    }

    if (consecutivePasses >= 2) {
      gameOver = true;
      showWinner();
      return;
    }

    // Player 2 random move
    delay(1000);
    randomMove(2);
    updateDisplay();
    updateScores();
    playerTurn = true;
    broadcast("Your turn.");

    if (consecutivePasses >= 2) {
      gameOver = true;
      showWinner();
    }

  }
}
