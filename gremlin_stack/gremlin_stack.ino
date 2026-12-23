// DEVICE: Seeed Grove Beginner Kit   |   Arduino IDE board: Arduino Uno
//
// GREMLIN STACK: a falling-block game for the Grove Beginner Kit
// Library to install: U8g2 (by oliver)
//
// Turn the board on its side, so the screen is tall.
// Knob               = move the block left and right
// Button             = rotate the block
// Cover light sensor = drop the block

#include <Wire.h>      // Lets the board talk to I2C parts (comes with Arduino)
#include <U8g2lib.h>   // Draws pictures and text on the OLED

// ---------- SETTINGS TO PLAY WITH ----------
#define SCREEN_TURN U8G2_R1        // Picture upside down? Use U8G2_R3
const bool KNOB_REVERSED = false;  // Block goes the wrong way? Use true
const bool BUZZER_ON = true;       // Use false for silent play
const int START_SPEED = 700;       // Time per step down in ms (less = faster)
const int DARK_PERCENT = 50;       // Drop when light falls below this percent

// The OLED. The "_1_" version uses very little memory, which the Uno needs.
U8G2_SSD1306_128X64_NONAME_1_HW_I2C oled(SCREEN_TURN, U8X8_PIN_NONE);

// ---------- PINS ----------
const int KNOB_PIN = A0;      // Knob
const int LIGHT_PIN = A6;     // Light sensor
const int LED_PIN = 4;        // LED
const int BUZZER_PIN = 5;     // Buzzer
const int BUTTON_PIN = 6;     // Button

// ---------- SIZES ----------
const int COLS = 10;          // The board is 10 squares wide
const int ROWS = 20;          // The board is 20 squares tall
const int CELL = 6;           // Each square is 6 pixels
const int LEFT = 2;           // Board starts 2 pixels from the left
const int TOP = 8;            // Board starts 8 pixels from the top

// ---------- THE 7 BLOCKS ----------
// Each number is a 4x4 picture. Each block has 4 rotations.
// Example: 0x4E40 is  .X..  then  XXX.  then  .X..  then an empty row
const unsigned int SHAPES[7][4] = {
  {0x0E00, 0x4440, 0x0E00, 0x4440},   // Twig: 3 in a line
  {0x4C00, 0x4600, 0x0640, 0x0C40},   // Elbow: a small corner
  {0x4E40, 0x4E40, 0x4E40, 0x4E40},   // Paw: a plus sign
  {0xAE00, 0x6460, 0x0EA0, 0xC4C0},   // Ears: a cup with two points
  {0x6600, 0x6600, 0x6600, 0x6600},   // Cheese: a square
  {0x4000, 0x4000, 0x4000, 0x4000},   // Crumb: fills a single gap
  {0x88E0, 0xE880, 0xE220, 0x22E0}    // Hook: a big corner
};

// ---------- GAME MEMORY ----------
unsigned int board[ROWS];     // Landed squares: one number per row
int bag[7];                   // The 7 blocks in shuffled order
int bagLeft = 0;              // How many blocks are left in the bag
int shape, turn;              // Falling block: which one, which rotation
int blockX, blockY;           // Falling block: where it is
int nextShape;                // The block that comes next
long score = 0;               // Your score
long best = 0;                // Best score since power-on
int lines = 0;                // How many lines you have cleared
bool playing = false;         // Is a game running?
unsigned long lastFall = 0;   // When the block last moved down

// ---------- CONTROL MEMORY ----------
int knob = 0;                 // Steady knob reading
int normalLight = 500;        // How bright the room is, measured at the start
bool covered = false;         // Is a hand over the light sensor?
bool buttonDown = false;      // Is the button held right now?
bool pressed = false;         // Has there been a new button press?
unsigned long buttonTime = 0; // When the button last changed

// ---------- SOUND ----------

void beep(int pitch, int time) {                 // Play a note, don't wait
  if (BUZZER_ON) tone(BUZZER_PIN, pitch, time);  // Only if sound is on
}

// ---------- CONTROLS ----------

void checkButton() {                             // Look for a new press
  bool down = digitalRead(BUTTON_PIN) == HIGH;   // Is it held now?
  if (down != buttonDown && millis() - buttonTime > 25) {  // Really changed?
    buttonDown = down;                           // Remember the new state
    buttonTime = millis();                       // Remember when
    if (down) pressed = true;                    // Just pressed: note it
  }
}

bool wasPressed() {                              // Was there a new press?
  checkButton();                                 // Look one more time
  bool answer = pressed;                         // Save the answer
  pressed = false;                               // Use each press only once
  return answer;                                 // Give the answer
}

bool justCovered() {                             // Did a hand just cover it?
  int light = analogRead(LIGHT_PIN);             // Measure the light
  long percent = 100L * light / normalLight;     // Compare to the normal room
  if (!covered && percent < DARK_PERCENT) {      // It just went dark?
    covered = true;                              // Remember that
    return true;                                 // Yes: drop!
  }
  if (covered && percent > DARK_PERCENT + 15) {  // Bright again?
    covered = false;                             // Ready for the next drop
  }
  return false;                                  // No new cover
}

void readKnob() {                                // Read the knob steadily
  int value = analogRead(KNOB_PIN);              // Take a reading
  if (KNOB_REVERSED) value = 1023 - value;       // Swap direction if needed
  if (abs(value - knob) > 6) knob = value;       // Ignore tiny jitters
}

// ---------- GAME RULES ----------

bool hasSquare(int s, int t, int row, int col) { // Is this bit of a block solid?
  return SHAPES[s][t] & (0x8000 >> (row * 4 + col));  // Look inside the number
}

bool fits(int t, int x, int y) {                 // Can the block be here?
  for (int row = 0; row < 4; row++) {            // Go through its 4 rows
    for (int col = 0; col < 4; col++) {          // Go through its 4 columns
      if (!hasSquare(shape, t, row, col)) continue;  // Empty: skip it
      int bx = x + col;                          // Column on the board
      int by = y + row;                          // Row on the board
      if (bx < 0 || bx >= COLS || by >= ROWS) return false;  // Outside
      if (by >= 0 && (board[by] & (1 << bx))) return false;  // Already taken
    }
  }
  return true;                                   // Nothing in the way
}

int pickShape() {                                // Get a block from the bag
  if (bagLeft == 0) {                            // Bag empty?
    for (int i = 0; i < 7; i++) bag[i] = i;      // Put all 7 blocks back
    for (int i = 6; i > 0; i--) {                // Shuffle them
      int other = random(i + 1);                 // Pick one to swap with
      int saved = bag[i];                        // Remember this one
      bag[i] = bag[other];                       // Swap, part 1
      bag[other] = saved;                        // Swap, part 2
    }
    bagLeft = 7;                                 // The bag is full again
  }
  bagLeft--;                                     // Take one out
  return bag[bagLeft];                           // Hand it over
}

void newBlock() {                                // Send in the next block
  shape = nextShape;                             // The waiting one goes first
  nextShape = pickShape();                       // Choose a new waiting one
  turn = 0;                                      // Not rotated yet
  blockX = 3;                                    // Start in the middle
  blockY = 0;                                    // Start at the top
  lastFall = millis();                           // Restart the fall timer
  if (!fits(turn, blockX, blockY)) gameOver();   // No room: you lose
}

void startGame() {                               // Begin a new game
  for (int row = 0; row < ROWS; row++) board[row] = 0;  // Empty the board
  score = 0;                                     // Reset the score
  lines = 0;                                     // Reset the lines
  normalLight = max(analogRead(LIGHT_PIN), 1);   // Learn the room's brightness
  covered = false;                               // Nothing over the sensor
  playing = true;                                // The game is on
  bagLeft = 0;                                   // Start with a fresh bag
  nextShape = pickShape();                       // Choose the first block
  newBlock();                                    // Send it in
  beep(660, 100);                                // Start sound
}

void gameOver() {                                // You lost
  playing = false;                               // Stop the game
  if (score > best) best = score;                // New record?
  drawGame();                                    // Show the final board
  for (int p = 600; p >= 150; p -= 50) {         // Slide the pitch down
    digitalWrite(LED_PIN, (p / 50) % 2);         // Flicker the LED
    beep(p, 70);                                 // Sad note
    delay(80);                                   // Wait for the note
  }
  digitalWrite(LED_PIN, LOW);                    // LED off
  delay(600);                                    // Look at your mess
  checkButton();                                 // Update the button
  pressed = false;                               // Forget old presses
}

void clearLines() {                              // Remove the full rows
  int cleared = 0;                               // Count them
  for (int row = ROWS - 1; row >= 0; row--) {    // From bottom to top
    if (board[row] != 0x3FF) continue;           // 0x3FF means all 10 filled
    for (int r = row; r > 0; r--) board[r] = board[r - 1];  // Move rows down
    board[0] = 0;                                // The top row is now empty
    cleared++;                                   // One more cleared
    row++;                                       // Check this row again
  }
  if (cleared == 0) return;                      // None: finished
  score += 50L * cleared * cleared * (lines / 10 + 1);  // Clear more at once!
  lines += cleared;                              // Add to the total
  for (int i = 0; i < cleared; i++) {            // One flash per line
    digitalWrite(LED_PIN, HIGH);                 // LED on
    beep(700 + i * 200, 60);                     // Rising notes
    delay(60);                                   // Hold it
    digitalWrite(LED_PIN, LOW);                  // LED off
    delay(30);                                   // Small gap
  }
}

void landBlock() {                               // Glue the block in place
  for (int row = 0; row < 4; row++) {            // Go through its rows
    for (int col = 0; col < 4; col++) {          // Go through its columns
      if (hasSquare(shape, turn, row, col)) {    // Solid here?
        board[blockY + row] |= 1 << (blockX + col);  // Fill the board square
      }
    }
  }
  beep(180, 30);                                 // Thud
  clearLines();                                  // Any full rows?
  newBlock();                                    // Next block, please
}

void rotateBlock() {                             // Turn the block
  int newTurn = (turn + 1) % 4;                  // The next rotation
  const int nudges[] = {0, -1, 1, -2, 2};        // Shift it if a wall blocks it
  for (int i = 0; i < 5; i++) {                  // Try each nudge
    if (fits(newTurn, blockX + nudges[i], blockY)) {  // Does it fit?
      turn = newTurn;                            // Yes: rotate
      blockX += nudges[i];                       // And shift
      beep(500, 20);                             // Click
      return;                                    // Done
    }
  }
}

void moveBlock() {                               // Follow the knob
  int first = 3;                                 // Leftmost solid column
  int last = 0;                                  // Rightmost solid column
  for (int row = 0; row < 4; row++) {            // Look through the block
    for (int col = 0; col < 4; col++) {          // Every column too
      if (hasSquare(shape, turn, row, col)) {    // Solid here?
        first = min(first, col);                 // Maybe the new leftmost
        last = max(last, col);                   // Maybe the new rightmost
      }
    }
  }
  int target = map(knob, 0, 1024, 0, COLS - (last - first)) - first;  // Goal
  while (blockX < target && fits(turn, blockX + 1, blockY)) blockX++;  // Right
  while (blockX > target && fits(turn, blockX - 1, blockY)) blockX--;  // Left
}

int landingRow() {                               // Where would it land?
  int y = blockY;                                // Start where it is
  while (fits(turn, blockX, y + 1)) y++;         // Go down until it is blocked
  return y;                                      // That is the spot
}

// ---------- DRAWING ----------

void drawGame() {                                // Draw the whole game
  int ghostY = landingRow();                     // Work out the landing spot
  oled.setFont(u8g2_font_4x6_tr);                // Tiny font
  oled.firstPage();                              // Start drawing in strips
  do {                                           // Repeat for each strip
    checkButton();                               // Catch presses meanwhile
    oled.setCursor(0, 6);                        // Top left
    oled.print(score);                           // Score
    oled.setCursor(36, 6);                       // Top middle
    oled.print('L');                             // L for level
    oled.print(lines / 10 + 1);                  // Level number
    oled.drawVLine(0, TOP, 120);                 // Left wall
    oled.drawVLine(63, TOP, 120);                // Right wall

    for (int row = 0; row < ROWS; row++) {       // Every row
      if (board[row] == 0) continue;             // Empty row: skip it
      for (int col = 0; col < COLS; col++) {     // Every column
        if (board[row] & (1 << col)) {           // Landed square here?
          oled.drawBox(LEFT + col * CELL, TOP + row * CELL, 5, 5);  // Draw it
        }
      }
    }

    for (int row = 0; row < 4; row++) {          // The falling block's rows
      for (int col = 0; col < 4; col++) {        // And its columns
        if (hasSquare(nextShape, 0, row, col)) { // Next block, top right
          oled.drawBox(54 + col * 2, row * 2, 2, 2);  // Draw it tiny
        }
        if (!hasSquare(shape, turn, row, col)) continue;  // Empty: skip it
        int px = LEFT + (blockX + col) * CELL;   // Sideways position
        oled.drawFrame(px, TOP + (ghostY + row) * CELL, 5, 5);  // Landing spot
        oled.drawBox(px, TOP + (blockY + row) * CELL, 5, 5);    // The block
      }
    }
  } while (oled.nextPage());                     // Until all strips are done
}

void drawMenu() {                                // Title or game over screen
  oled.firstPage();                              // Start drawing in strips
  do {                                           // Repeat for each strip
    checkButton();                               // Catch presses meanwhile
    oled.setFont(u8g2_font_6x10_tr);             // Bigger font
    oled.setCursor(11, 10);                      // Top line
    oled.print(F("GREMLIN"));                    // Title, part 1
    oled.setCursor(17, 21);                      // Second line
    oled.print(F("STACK"));                      // Title, part 2
    oled.drawTriangle(24, 92, 24, 99, 8, 88);    // Left ear
    oled.drawTriangle(40, 92, 40, 99, 56, 88);   // Right ear
    oled.drawBox(22, 89, 20, 15);                // Square gremlin head
    oled.setDrawColor(0);                        // Dark pixels
    oled.drawBox(26, 93, 3, 3);                  // Left eye
    oled.drawBox(35, 93, 3, 3);                  // Right eye
    oled.drawBox(27, 99, 10, 2);                 // Mouth
    oled.setDrawColor(1);                        // Lit pixels
    oled.setFont(u8g2_font_4x6_tr);              // Tiny font
    oled.setCursor(4, 36);                       // Below the title
    oled.print(F("Score "));                     // Label
    oled.print(score);                           // Last score
    oled.setCursor(4, 46);                       // Next line
    oled.print(F("Best  "));                     // Label
    oled.print(best);                            // Best score
    oled.setCursor(4, 60);                       // Instructions
    oled.print(F("Knob   move"));                // How to move
    oled.setCursor(4, 69);                       // Next line
    oled.print(F("Button rotate"));              // How to rotate
    oled.setCursor(4, 78);                       // Next line
    oled.print(F("Cover  drop"));                // How to drop
    oled.setCursor(8, 120);                      // Near the bottom
    oled.print(F("PRESS BUTTON"));               // How to start
  } while (oled.nextPage());                     // Until all strips are done
}

// ---------- MAIN PROGRAM ----------

void setup() {                                   // Runs once at the start
  pinMode(BUZZER_PIN, OUTPUT);                   // Buzzer sends sound out
  pinMode(LED_PIN, OUTPUT);                      // LED sends light out
  pinMode(BUTTON_PIN, INPUT);                    // Button is listened to
  oled.begin();                                  // Start the screen
}

void loop() {                                    // Runs forever
  if (!playing) {                                // No game running?
    drawMenu();                                  // Show the menu
    if (wasPressed()) {                          // Button pressed?
      randomSeed(micros());                      // Your timing shuffles blocks
      startGame();                               // Go!
    }
    return;                                      // Skip the rest
  }

  readKnob();                                    // Where is the knob?
  if (wasPressed()) rotateBlock();               // Button: rotate
  moveBlock();                                   // Knob: move

  int fallTime = max(START_SPEED - (lines / 10) * 60, 120);  // Speeds up

  if (justCovered()) {                           // Hand over the sensor?
    int y = landingRow();                        // Find the landing spot
    score += y - blockY;                         // 1 point per row dropped
    blockY = y;                                  // Jump down there
    landBlock();                                 // And land
  } else if (millis() - lastFall > (unsigned long)fallTime) {  // Time to fall?
    lastFall = millis();                         // Restart the timer
    if (fits(turn, blockX, blockY + 1)) blockY++;  // Free below: move down
    else landBlock();                            // Blocked: land
  }

  if (playing) drawGame();                       // Show the result
}
