#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// Display settings
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
// Create the display object using I2C communication
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// --- HARDWARE PINS ---
// Player 1 pins (Analog for movement, Digital for selection button)
const int J1_X = A0, J1_Y = A1, J1_SW = 4;
// Player 2 pins
const int J2_X = A2, J2_Y = A3, J2_SW = 2;
// Passive buzzer pin for audio feedback
const int BUZZER = 8;

// --- GAME STATES ---
// Enum to manage the flow of the application (Menu -> Game -> Post-Game results)
enum State { MENU, TTT_GAME, TTT_POST };
State currentState = MENU;

// --- GLOBAL VARIABLES ---
int scoreX = 0, scoreO = 0;
int board[3][3] = {0}; // 3x3 matrix: 0=empty, 1=X, 2=O
int cursorX = 1, cursorY = 1; // Current selected cell coordinates (0 to 2)
int currentPlayer = 1; // Tracks whose turn it is (1 or 2)
int tttWinner = 0; // 0: Draw, 1: X wins, 2: O wins
bool vsBot = false; // Game mode flag (player vs player or player vs bot)
int menuSelection = 0; // 0: Single Player, 1: Multi Player

// Visual constants for the grid drawing
const int GRID_OFFSET_Y = 12; 
const int CELL_W = 42;        
const int CELL_H = 17;        

void setup() {
  // Set pin modes for joysticks (Pullup ensures the button is HIGH until pressed)
  pinMode(J1_SW, INPUT_PULLUP);
  pinMode(J2_SW, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);

  // Initialize random seed using noise from an unconnected analog pin
  randomSeed(analogRead(A5));

  // Start the OLED display at I2C address 0x3C
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    for(;;); // Halt if display is not found
  }
  
  display.clearDisplay();
  tone(BUZZER, 1000, 200); // Startup beep
}

// --- AUDIO FUNCTIONS ---
// Sequence of tones played when a player wins
void playVictorySound() {
  int melody[] = {523, 659, 784, 1047}; 
  for (int i = 0; i < 4; i++) {
    tone(BUZZER, melody[i], 150);
    delay(200);
  }
}

// Low frequency beep for draws
void playDrawSound() {
  tone(BUZZER, 400, 200);
  delay(250);
  tone(BUZZER, 300, 400);
}

// --- BOT LOGIC ---
// Simple AI that finds a random empty cell on the board
void botMove() {
  delay(600); // Delay to simulate "thinking" time
  int r, c;

  while (true) {
    r = random(0, 3);
    c = random(0, 3);
    if (board[r][c] == 0) {
      board[r][c] = 2; // If cell is empty, place OO
      break;
    }
  }
}

// --- MENU LOGIC ---
// Renders the mode selection screen and handles J1 input to choose mode
void drawMenu() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  
  // Draw decorative frame lines
  display.drawFastHLine(10, 5, 108, SSD1306_WHITE);
  display.setTextSize(1); 
  display.setCursor(31, 15);
  display.print(F("Tic-tac-toe")); // F() macro saves RAM by storing string in Flash
  display.drawFastHLine(10, 28, 108, SSD1306_WHITE);
  
  // Display game options with a selection cursor ">"
  display.setCursor(20, 35);
  if(menuSelection == 0) {
    display.print(F("> "));
  }
  display.print(F("1 Player (VS BOT)"));
  
  display.setCursor(20, 50);
  if(menuSelection == 1) {
    display.print(F("> "));
  }
  display.print(F("2 Players"));
  
  display.display();

  // Read Joystick 1 Y-axis to navigate menu
  int yVal = analogRead(J1_Y);
  if (yVal < 300) {
    menuSelection = 0;
    tone(BUZZER, 800, 30);
    delay(200);
  }
  if (yVal > 700) {
    menuSelection = 1;
    tone(BUZZER, 800, 30);
    delay(200);
  }

  // Confirm selection with any joystick button
  if (digitalRead(J1_SW) == LOW || digitalRead(J2_SW) == LOW) {
    vsBot = (menuSelection == 0); // Apply selected mode
    tone(BUZZER, 1200, 100);

    memset(board, 0, sizeof(board)); // Clean the table for new game
    currentPlayer = 1; // Player 1 always starts from menu
    cursorX = 1;
    cursorY = 1;
    
    currentState = TTT_GAME; // Transition to gameplay
    delay(300);
  }

}

// --- GAME GRID RENDERING ---
// Draws the scoreboard and the 3x3 grid containing Xs and Os
void drawTTTGrid() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  
  // Score UI
  display.setCursor(2, 2); 
  display.print(F("X: "));
  display.print(scoreX);
  display.setCursor(95, 2); 
  display.print(F("O: "));
  display.print(scoreO);

  // Draw grid lines
  display.drawFastHLine(0, 11, 128, SSD1306_WHITE); // Horizontal header line
  display.drawFastVLine(CELL_W, 12, 52, SSD1306_WHITE); // Vertical separator 1
  display.drawFastVLine(CELL_W * 2, 12, 52, SSD1306_WHITE); // Vertical separator 2
  display.drawFastHLine(0, 12 + CELL_H, 128, SSD1306_WHITE); // Horizontal separator 1
  display.drawFastHLine(0, 12 + CELL_H * 2, 128, SSD1306_WHITE); // Horizontal separator 2

  // Iterate through board matrix to draw contents
  for (int i = 0; i < 3; i++) {
    for (int j = 0; j < 3; j++) {
      int cellX = j * CELL_W;
      int cellY = 12 + i * CELL_H;

      if (board[i][j] != 0) {
        display.setTextSize(2);
        display.setCursor(cellX + 16, cellY + 2);
        if (board[i][j] == 1) {
          display.print(F("X"));
        } else {
          display.print(F("O"));
        }
      }

      // Draw selection rectangle only if the cell is focused by the active player's cursor
      if (i == cursorY && j == cursorX) {
        display.drawRect(cellX + 3, cellY + 2, CELL_W - 6, CELL_H - 3, SSD1306_WHITE);
      }
    }
  }
  display.display();
}

// Logic to check 8 possible win paths (3 rows, 3 columns, 2 diagonals)
bool checkWin() {
  for (int i = 0; i < 3; i++) {
    if (board[i][0] != 0 && board[i][0] == board[i][1] && board[i][1] == board[i][2]) {
      return true; // Horizontal
    }
    if (board[0][i] != 0 && board[0][i] == board[1][i] && board[1][i] == board[2][i]) {
      return true; // Vertical
    }
  }

  // Diagonals
  if (board[0][0] != 0 && board[0][0] == board[1][1] && board[1][1] == board[2][2]) {
    return true;
  }
  if (board[0][2] != 0 && board[0][2] == board[1][1] && board[1][1] == board[2][0]) {
    return true;
  }
  
  return false;
}

// Logic to check if all cells are filled without a winner
bool checkDraw() {
  for (int i = 0; i < 3; i++){
    for (int j = 0; j < 3; j++) {
      if (board[i][j] == 0) {
        return false; // Found an empty cell
      }
    }
  }
    
  return true; // No empty cells left
}

// --- MAIN GAME LOOP ---
// Handles turn-based input, movement, AI execution, and win verification
void tttGameLoop() {
  // If it's the Bot's turn (Single Player mode, Player 2)
  if (vsBot && currentPlayer == 2) {
    botMove();
    
    if (checkWin()) {
      scoreO++;
      tttWinner = 2;
      playVictorySound();
      currentState = TTT_POST;
    } else if (checkDraw()) {
      tttWinner = 0;
      playDrawSound();
      currentState = TTT_POST;
    } else {
      currentPlayer = 1; // Switch back to human
      cursorX = 1; // Reset cursor to center
      cursorY = 1;
    }

    return;
  }
  
  drawTTTGrid();
  int xVal, yVal, swVal;

  // Capture inputs based on whose turn it is
  if (currentPlayer == 1) { 
    xVal = analogRead(J1_X); 
    yVal = analogRead(J1_Y); 
    swVal = digitalRead(J1_SW); 

    // Human Player 1 Movement
    if (xVal < 300) {
      cursorX = max(0, cursorX - 1);
      tone(BUZZER, 800, 30);
      delay(200);
    }
    if (xVal > 700) {
      cursorX = min(2, cursorX + 1);
      tone(BUZZER, 800, 30);
      delay(200);
    }
    
    // Mișcare Y (Verticală)
    if (yVal < 300) {
      cursorY = max(0, cursorY - 1);
      tone(BUZZER, 800, 30);
      delay(200);
    }
    if (yVal > 700) {
      cursorY = min(2, cursorY + 1);
      tone(BUZZER, 800, 30);
      delay(200);
    }
  } 
  else { 
    // Human Player 2 Movement (with software axis correction for orientation)
    int rawX2 = analogRead(J2_X); 
    int rawY2 = analogRead(J2_Y); 
    swVal = digitalRead(J2_SW); 

    if (rawY2 < 300) {
      cursorX = max(0, cursorX - 1);
      tone(BUZZER, 800, 30);
      delay(200);
    }
    if (rawY2 > 700) {
      cursorX = min(2, cursorX + 1);
      tone(BUZZER, 800, 30);
      delay(200);
    }
    
    if (rawX2 < 300) {
      cursorY = max(0, cursorY - 1);
      tone(BUZZER, 800, 30);
      delay(200);
    }
    if (rawX2 > 700) {
      cursorY = min(2, cursorY + 1);
      tone(BUZZER, 800, 30);
      delay(200);
    }
  }

  // Handle cell selection button press
  if (swVal == LOW) {
    if (board[cursorY][cursorX] == 0) { // Check if cell is not already taken
      board[cursorY][cursorX] = currentPlayer;
      tone(BUZZER, 1000, 100);
      
      if (checkWin()) {
        if(currentPlayer == 1) {
          scoreX++;
        } else {
          scoreO++;
        }
        
        tttWinner = currentPlayer;
        playVictorySound();
        currentState = TTT_POST; // Transition to results
      } else if (checkDraw()) {
        tttWinner = 0; // Draw
        playDrawSound();
        currentState = TTT_POST;
      } else {
        // Toggle turns and reset cursor position for the next player
        currentPlayer = (currentPlayer == 1) ? 2 : 1;
        cursorX = 1; cursorY = 1;
      }
      
      delay(300);
    } else {
      // Error sound for occupied cell
      tone(BUZZER, 200, 200);
      delay(200);
    }
  }
}

// --- RESULTS SCREEN ---
// Displays result and allows player to Continue, Reset Scores, or go back to Main Menu
void drawPostGame() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(35, 2);
  
  if (tttWinner == 0) {
    display.print(F("DRAW!"));
  } else {
    display.print(F("WINNER: P"));
    display.print(tttWinner);
  }
  
  display.drawFastHLine(0, 12, 128, SSD1306_WHITE);
  
  // Post-game navigation (using J1 Y-axis)
  int yVal = analogRead(J1_Y);
  static int postSel = 0;
  if (yVal < 300) {
    postSel = max(0, postSel - 1);
    tone(BUZZER, 800, 30);
    delay(200);
  }
  if (yVal > 700) {
    postSel = min(2, postSel + 1);
    tone(BUZZER, 800, 30);
    delay(200);
  }

  display.setCursor(15, 25);
  if(postSel == 0) {
    display.print(F("> "));
  }
  display.print(F("Continue"));
  display.setCursor(15, 40);
  if(postSel == 1) {
    display.print(F("> "));
  }
  display.print(F("Reset Score"));
  display.setCursor(15, 55);
  if(postSel == 2) {
    display.print(F("> "));
  }
  display.print(F("Back to Menu"));
  display.display();

  // Execute selection
  if (digitalRead(J1_SW) == LOW || digitalRead(J2_SW) == LOW) {
    tone(BUZZER, 1200, 100);
    memset(board, 0, sizeof(board)); // Clear the board array
    cursorX = 1;
    cursorY = 1;
    
    if (postSel == 1) {
      scoreX = 0;
      scoreO = 0;
      currentPlayer = 1;
      currentState = TTT_GAME;
    } else if (postSel == 2) {
      scoreX = 0;
      scoreO = 0;
      currentPlayer = 1;
      currentState = MENU;
    } else {
      if (tttWinner != 0) {
        currentPlayer = tttWinner;
      } else {
        currentPlayer = 1;
      }
      
      currentState = TTT_GAME; // Just continue
    }
    
    delay(300);
  }
}

// Standard Arduino loop - calls the function based on the current machine state
void loop() {
  switch (currentState) {
    case MENU:
      drawMenu();
      break;
    case TTT_GAME:
      tttGameLoop();
      break;
    case TTT_POST:
      drawPostGame();
      break;
    default:
      currentState = MENU;
      break;
  }
}