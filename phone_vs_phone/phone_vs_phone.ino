#include <Adafruit_NeoPixel.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

#define LED_PIN 4
#define NUM_LEDS 600
#define BOARD_SIZE 19
#define LEDS_PER_ROW 19
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

// BLE UUIDs - unique for each player
#define SERVICE_UUID        "12345678-1234-1234-1234-123456789000"
#define CHAR_P1_UUID        "12345678-1234-1234-1234-123456789001"  // Player 1 write
#define CHAR_P2_UUID        "12345678-1234-1234-1234-123456789002"  // Player 2 write
#define CHAR_NOTIFY_UUID    "12345678-1234-1234-1234-123456789003"  // Broadcast notify

Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);
Adafruit_SSD1306 display1(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
Adafruit_SSD1306 display2(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire1, -1);

BLEServer* pServer = nullptr;
BLECharacteristic* pCharP1 = nullptr;
BLECharacteristic* pCharP2 = nullptr;
BLECharacteristic* pCharNotify = nullptr;

int board[BOARD_SIZE][BOARD_SIZE];
int lastBoard[BOARD_SIZE][BOARD_SIZE];
int score1 = 0;
int score2 = 0;
bool playerTurn = true; // true = player 1, false = player 2
bool gameOver = false;
int consecutivePasses = 0;

// Move buffers written by BLE callbacks
volatile bool p1MoveReady = false;
volatile bool p2MoveReady = false;
String p1Move = "";
String p2Move = "";

// ===== BLE CALLBACKS =====

class P1Callback : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* pChar) {
    p1Move = String(pChar->getValue().c_str());
    p1Move.trim();
    p1MoveReady = true;
  }
};

class P2Callback : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* pChar) {
    p2Move = String(pChar->getValue().c_str());
    p2Move.trim();
    p2MoveReady = true;
  }
};

// ===== BROADCAST =====

void broadcast(String msg) {
  Serial.println(msg);
  if (pCharNotify) {
    pCharNotify->setValue(msg.c_str());
    pCharNotify->notify();
  }
}

// ===== DISPLAY =====

void updateDisplay() {
  strip.clear();
  for (int r = 0; r < BOARD_SIZE; r++)
    for (int c = 0; c < BOARD_SIZE; c++) {
      int idx = ledIndex(r, c);
      if (board[r][c] == 1) strip.setPixelColor(idx, strip.Color(255, 0, 0));
      else if (board[r][c] == 2) strip.setPixelColor(idx, strip.Color(0, 255, 0));
      else strip.setPixelColor(idx, strip.Color(0, 0, 255));
    }
  strip.show();
}

int ledIndex(int row, int col) {
  int base = row * LEDS_PER_ROW;
  if (row % 2 == 0) return base + col;
  else return base + (BOARD_SIZE - 1 - col);
}

void updateScores() {
  display1.clearDisplay(); display1.setRotation(2); display1.setTextSize(2);
  display1.setTextColor(WHITE); display1.setCursor(0, 0); display1.println("Player 1");
  display1.setTextSize(3); display1.setCursor(40, 30); display1.println(score1);
  display1.display();

  display2.clearDisplay(); display2.setRotation(2); display2.setTextSize(2);
  display2.setTextColor(WHITE); display2.setCursor(0, 0); display2.println("Player 2");
  display2.setTextSize(3); display2.setCursor(40, 30); display2.println(score2);
  display2.display();
}

void showWinner() {
  String winner;
  if (score1 > score2) winner = "P1 Wins!";
  else if (score2 > score1) winner = "P2 Wins!";
  else winner = "Draw!";
  broadcast("Game over! P1:" + String(score1) + " P2:" + String(score2) + " " + winner);

  display1.clearDisplay(); display1.setRotation(2); display1.setTextSize(2);
  display1.setTextColor(WHITE); display1.setCursor(0, 0); display1.println("Game Over");
  display1.setTextSize(1); display1.setCursor(0, 24);
  display1.print("P1: "); display1.println(score1);
  display1.print("P2: "); display1.println(score2);
  display1.setTextSize(2); display1.setCursor(0, 48); display1.println(winner);
  display1.display();

  display2.clearDisplay(); display2.setRotation(2); display2.setTextSize(2);
  display2.setTextColor(WHITE); display2.setCursor(0, 0); display2.println("Game Over");
  display2.setTextSize(1); display2.setCursor(0, 24);
  display2.print("P1: "); display2.println(score1);
  display2.print("P2: "); display2.println(score2);
  display2.setTextSize(2); display2.setCursor(0, 48); display2.println(winner);
  display2.display();
}

// ===== BOARD UTILS =====

void copyBoard(int src[BOARD_SIZE][BOARD_SIZE], int dst[BOARD_SIZE][BOARD_SIZE]) {
  for (int r = 0; r < BOARD_SIZE; r++)
    for (int c = 0; c < BOARD_SIZE; c++) dst[r][c] = src[r][c];
}

bool boardsEqual(int a[BOARD_SIZE][BOARD_SIZE], int b[BOARD_SIZE][BOARD_SIZE]) {
  for (int r = 0; r < BOARD_SIZE; r++)
    for (int c = 0; c < BOARD_SIZE; c++)
      if (a[r][c] != b[r][c]) return false;
  return true;
}

bool visited[BOARD_SIZE][BOARD_SIZE];

int countLiberties(int row, int col, int color) {
  if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) return 0;
  if (visited[row][col]) return 0;
  if (board[row][col] == 0) return 1;
  if (board[row][col] != color) return 0;
  visited[row][col] = true;
  return countLiberties(row-1,col,color) + countLiberties(row+1,col,color) +
         countLiberties(row,col-1,color) + countLiberties(row,col+1,color);
}

int countGroupSize(int row, int col, int color) {
  if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) return 0;
  if (visited[row][col]) return 0;
  if (board[row][col] != color) return 0;
  visited[row][col] = true;
  return 1 + countGroupSize(row-1,col,color) + countGroupSize(row+1,col,color) +
             countGroupSize(row,col-1,color) + countGroupSize(row,col+1,color);
}

void removeGroup(int row, int col, int color) {
  if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) return;
  if (board[row][col] != color) return;
  board[row][col] = 0;
  removeGroup(row-1,col,color); removeGroup(row+1,col,color);
  removeGroup(row,col-1,color); removeGroup(row,col+1,color);
}

void checkCaptures(int row, int col, int opponent) {
  int dr[] = {-1,1,0,0}; int dc[] = {0,0,-1,1};
  for (int d = 0; d < 4; d++) {
    int nr = row+dr[d]; int nc = col+dc[d];
    if (nr < 0 || nr >= BOARD_SIZE || nc < 0 || nc >= BOARD_SIZE) continue;
    if (board[nr][nc] == opponent) {
      memset(visited, false, sizeof(visited));
      if (countLiberties(nr,nc,opponent) == 0) {
        memset(visited, false, sizeof(visited));
        int captured = countGroupSize(nr,nc,opponent);
        if (opponent == 1) score2 += captured; else score1 += captured;
        removeGroup(nr,nc,opponent);
      }
    }
  }
}

bool isValidMove(int row, int col, int color) {
  if (board[row][col] != 0) return false;
  int opponent = (color==1) ? 2 : 1;
  int tempBoard[BOARD_SIZE][BOARD_SIZE]; copyBoard(board, tempBoard);
  int ts1 = score1; int ts2 = score2;
  board[row][col] = color; checkCaptures(row,col,opponent);
  bool ko = boardsEqual(board, lastBoard);
  memset(visited, false, sizeof(visited));
  bool suicide = (countLiberties(row,col,color) == 0);
  copyBoard(tempBoard, board); score1 = ts1; score2 = ts2;
  return !ko && !suicide;
}

bool placeMove(int row, int col, int color) {
  int opponent = (color==1) ? 2 : 1;
  int tempBoard[BOARD_SIZE][BOARD_SIZE]; copyBoard(board, tempBoard);
  int ts1 = score1; int ts2 = score2;
  board[row][col] = color; checkCaptures(row,col,opponent);
  if (boardsEqual(board, lastBoard)) { copyBoard(tempBoard,board); score1=ts1; score2=ts2; return false; }
  memset(visited, false, sizeof(visited));
  if (countLiberties(row,col,color) == 0) { copyBoard(tempBoard,board); score1=ts1; score2=ts2; return false; }
  copyBoard(tempBoard, lastBoard); return true;
}

bool parseInput(String input, int &row, int &col) {
  input.trim(); input.toUpperCase();
  if (input == "PASS" || input == "-") { row = -1; col = -1; return true; }
  if (input.length() < 2) return false;
  char colChar = input.charAt(0);
  if (colChar >= 'I') colChar--;
  col = colChar - 'A';
  row = input.substring(1).toInt() - 1;
  if (col < 0 || col >= BOARD_SIZE || row < 0 || row >= BOARD_SIZE) return false;
  return true;
}

// ===== HANDLE TURN =====

void handleTurn(int color) {
  String label = (color == 1) ? "Player 1 (Red)" : "Player 2 (Green)";
  broadcast(label + " turn. Format: A1 to T19, or - to pass");

  // Clear the move flag for this player
  if (color == 1) p1MoveReady = false;
  else p2MoveReady = false;

  while (true) {
    // Check for move from the correct player
    bool moveReady = (color == 1) ? p1MoveReady : p2MoveReady;
    if (!moveReady) continue;

    String input = (color == 1) ? p1Move : p2Move;
    if (color == 1) p1MoveReady = false;
    else p2MoveReady = false;

    input.trim();
    if (input.length() == 0) continue;

    int row, col;
    if (!parseInput(input, row, col)) {
      broadcast("Invalid input. Format: A1 to T19, or - to pass");
      continue;
    }

    if (row == -1) {
      broadcast(label + " passes");
      consecutivePasses++;
      return;
    }

    if (board[row][col] != 0) { broadcast("Intersection occupied"); continue; }
    if (!isValidMove(row, col, color)) { broadcast("Invalid move"); continue; }

    if (placeMove(row, col, color)) {
      broadcast(label + " played at " + input);
      consecutivePasses = 0;
      updateDisplay();
      updateScores();
      return;
    }
  }
}

// ===== SETUP =====

void setup() {
  Serial.begin(115200);

  Wire.begin(21, 22);
  Wire1.begin(19, 18);
  display1.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display2.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  strip.begin();
  randomSeed(analogRead(0));
  memset(board, 0, sizeof(board));
  memset(lastBoard, 0, sizeof(lastBoard));

  // Init BLE
  BLEDevice::init("GoBoard");
  pServer = BLEDevice::createServer();

  BLEService* pService = pServer->createService(SERVICE_UUID);

  // Player 1 characteristic - write only
  pCharP1 = pService->createCharacteristic(
    CHAR_P1_UUID,
    BLECharacteristic::PROPERTY_WRITE
  );
  pCharP1->setCallbacks(new P1Callback());

  // Player 2 characteristic - write only
  pCharP2 = pService->createCharacteristic(
    CHAR_P2_UUID,
    BLECharacteristic::PROPERTY_WRITE
  );
  pCharP2->setCallbacks(new P2Callback());

  // Notify characteristic - both players subscribe to this for game messages
  pCharNotify = pService->createCharacteristic(
    CHAR_NOTIFY_UUID,
    BLECharacteristic::PROPERTY_NOTIFY
  );
  pCharNotify->addDescriptor(new BLE2902());

  pService->start();

  BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  BLEDevice::startAdvertising();

  updateDisplay();
  updateScores();

  Serial.println("GoBoard BLE ready.");
  Serial.println("Player 1: connect and write to characteristic " CHAR_P1_UUID);
  Serial.println("Player 2: connect and write to characteristic " CHAR_P2_UUID);
  Serial.println("Both: subscribe to " CHAR_NOTIFY_UUID " for game messages");
}

// ===== LOOP =====

void loop() {
  if (gameOver) return;
  handleTurn(playerTurn ? 1 : 2);
  playerTurn = !playerTurn;
  if (consecutivePasses >= 2) { gameOver = true; showWinner(); }
}
