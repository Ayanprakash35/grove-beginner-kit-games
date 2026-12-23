// DEVICE: Seeed Grove Beginner Kit   |   Arduino IDE board: Arduino Uno
//
// TRAFFIC RACER for the Grove Beginner Kit
// Library to install: U8g2 (by oliver)
//
// Tilt the board     = steer
// Knob               = gas pedal
// Cover light sensor = brakes
// Button             = horn (polite drivers move out of the way)
// Clap or shout      = nitro boost

#include <Wire.h>      // Lets the board talk to I2C parts (comes with Arduino)
#include <U8g2lib.h>   // Draws pictures and text on the OLED

// ---------- SETTINGS TO PLAY WITH ----------
#define SCREEN_TURN U8G2_R2        // Picture upside down? Use U8G2_R0
const bool KNOB_REVERSED = false;  // Gas works backwards? Use true
const bool BUZZER_ON = true;       // Use false for silent driving
const int TOP_SPEED = 160;         // Fastest speed without nitro
const int TRAFFIC_SPEED = 50;      // How fast the other cars drive
const int FULL_TILT = 6000;        // Smaller = more sensitive steering
const int CLAP_LEVEL = 350;        // Smaller = nitro is easier to set off
const int DARK_PERCENT = 50;       // Brake when light falls below this percent

// The OLED. The "_1_" version uses very little memory, which the Uno needs.
U8G2_SSD1306_128X64_NONAME_1_HW_I2C oled(SCREEN_TURN, U8X8_PIN_NONE);

// ---------- PINS ----------
const int KNOB_PIN = A0;      // Knob
const int SOUND_PIN = A2;     // Sound sensor
const int LIGHT_PIN = A6;     // Light sensor
const int LED_PIN = 4;        // LED
const int BUZZER_PIN = 5;     // Buzzer
const int BUTTON_PIN = 6;     // Button

// ---------- ROAD ----------
const int HORIZON = 22;       // The road starts at this height
const int DEPTH = 42;         // The road is this many pixels tall
const int LANE = 66;          // Lanes are at -66, 0 and 66
const int CARS = 4;           // Number of other cars

struct Car {                  // What we remember about each car
  float z;                    // How far ahead it is
  float x;                    // Where it is across the road
  int lane;                   // The lane it wants: -1, 0 or 1
  bool truck;                 // Is it a tall truck?
  bool polite;                // Does it listen to your horn?
};
Car cars[CARS];               // All the other cars, farthest first

// ---------- GAME MEMORY ----------
int stage = 0;                // 0 = hold level, 1 = tilt left, 2 = driving
bool knowsLeft = false;       // Has it learned which way is left?
float speed = 0;              // Your speed
float playerX = 0;            // Where you are across the road
float distance = 0;           // How far you have driven
float curve = 0;              // How bent the road is now
float nextCurve = 0;          // The bend it is changing into
float curveEnds = 0;          // Distance where the next bend begins
float heading = 0;            // Slides the mountains sideways
long bonus = 0;               // Points from passing cars
long best = 0;                // Best score since power-on
int passed = 0;               // Cars you have passed
int lives = 3;                // Lives left
int nitros = 3;               // Nitro boosts left
int nextNitro = 10;           // Passing this many cars earns a nitro
unsigned long nitroUntil = 0; // Nitro runs until this time
unsigned long safeUntil = 0;  // You can't crash until this time
unsigned long closeUntil = 0; // Show "CLOSE!" until this time
unsigned long lastFrame = 0;  // When the last picture was made

// ---------- CONTROL MEMORY ----------
int tiltAddress = 0;          // I2C address of the accelerometer
int tilt[3];                  // Latest reading: x, y and z
int level[3];                 // Reading when the board is held level
int steerAxis = 0;            // Which of x, y, z does the steering
int steerSign = 1;            // Which direction is right
float steer = 0;              // -100 is full left, 100 is full right
int normalLight = 500;        // Room brightness, measured at the start
bool braking = false;         // Is a hand over the light sensor?
bool buttonDown = false;      // Is the button held right now?
bool pressed = false;         // Has there been a new press?
unsigned long buttonTime = 0; // When the button last changed
int soundLow = 1023;          // Quietest sound reading in this frame
int soundHigh = 0;            // Loudest sound reading in this frame
unsigned long deafUntil = 0;  // Ignore the game's own beeps until this time

// ---------- SOUND ----------

void beep(int pitch, int time) {                 // Play a note, don't wait
  if (BUZZER_ON) tone(BUZZER_PIN, pitch, time);  // Only if sound is on
  deafUntil = millis() + time + 250;             // Don't mistake it for a clap
}

// ---------- TILT SENSOR ----------

void tiltWrite(byte where, byte value) {         // Change one sensor setting
  Wire.beginTransmission(tiltAddress);           // Call the sensor
  Wire.write(where);                             // Say which setting
  Wire.write(value);                             // Say the new value
  Wire.endTransmission();                        // Hang up
}

bool findTilt() {                                // Look for the sensor
  for (int address = 0x18; address <= 0x19; address++) {  // Two places to look
    Wire.beginTransmission(address);             // Call this address
    if (Wire.endTransmission() == 0) {           // Did somebody answer?
      tiltAddress = address;                     // Remember where it is
      tiltWrite(0x20, 0x57);                     // Switch on, 100 times a second
      tiltWrite(0x23, 0x88);                     // Use the most precise mode
      return true;                               // Found it
    }
  }
  return false;                                  // Nobody answered
}

void readTilt() {                                // Get x, y and z
  Wire.beginTransmission(tiltAddress);           // Call the sensor
  Wire.write(0x28 | 0x80);                       // Ask for all the readings
  Wire.endTransmission(false);                   // Keep the line open
  if (Wire.requestFrom(tiltAddress, 6) < 6) return;  // No answer: keep the old
  for (int i = 0; i < 3; i++) {                  // For x, y and z
    byte low = Wire.read();                      // First half of the number
    byte high = Wire.read();                     // Second half
    tilt[i] = (int16_t)((high << 8) | low);      // Join the halves
  }
}

bool learnLeft() {                               // Work out which way is left
  long biggest = 0;                              // Biggest change so far
  for (int i = 0; i < 3; i++) {                  // Check x, y and z
    long change = (long)tilt[i] - level[i];      // Change since held level
    if (abs(change) > biggest) {                 // Bigger than the others?
      biggest = abs(change);                     // Remember it
      steerAxis = i;                             // Steer with this one
      steerSign = change < 0 ? 1 : -1;           // Left must be negative
    }
  }
  return biggest > 2000;                         // Was it tilted enough?
}

void readSteering() {                            // Turn tilt into steering
  readTilt();                                    // Fresh reading
  float amount = ((float)tilt[steerAxis] - level[steerAxis]) * steerSign;
  amount = constrain(amount * 100 / FULL_TILT, -100, 100);  // Make it -100 to 100
  if (abs(amount) < 10) amount = 0;              // Ignore shaky hands
  steer += (amount - steer) * 0.5;               // Smooth it out
}

// ---------- OTHER CONTROLS ----------

void senseInputs() {                             // Runs many times per picture
  bool down = digitalRead(BUTTON_PIN) == HIGH;   // Is the button held?
  if (down != buttonDown && millis() - buttonTime > 25) {  // Really changed?
    buttonDown = down;                           // Remember the new state
    buttonTime = millis();                       // Remember when
    if (down) pressed = true;                    // Just pressed: note it
  }
  for (int i = 0; i < 10; i++) {                 // Listen 10 times
    int sound = analogRead(SOUND_PIN);           // Take a sound reading
    soundLow = min(soundLow, sound);             // Keep the lowest
    soundHigh = max(soundHigh, sound);           // Keep the highest
  }
}

bool wasPressed() {                              // Was there a new press?
  bool answer = pressed;                         // Save the answer
  pressed = false;                               // Use each press only once
  return answer;                                 // Give the answer
}

bool heardClap() {                               // Was there a loud noise?
  bool loud = soundHigh - soundLow > CLAP_LEVEL; // Big wobble means loud
  soundLow = 1023;                               // Reset for the next picture
  soundHigh = 0;                                 // Reset this too
  return loud && millis() > deafUntil;           // Ignore our own beeps
}

// ---------- GAME RULES ----------

long getScore() {                                // Work out the score
  return (long)(distance / 20) + bonus;          // Distance plus bonuses
}

void newCar(int i) {                             // Put a car far ahead
  float farthest = 250;                          // Never closer than this
  for (int j = 0; j < CARS; j++) {               // Look at the other cars
    if (j != i) farthest = max(farthest, cars[j].z);  // Find the farthest
  }
  int gap = max(200 - passed, 110);              // Traffic gets busier
  cars[i].z = farthest + gap + random(80);       // Go behind that one
  cars[i].lane = random(-1, 2);                  // Pick a lane
  cars[i].x = cars[i].lane * LANE;               // Start in that lane
  cars[i].truck = random(4) == 0;                // 1 in 4 is a truck
  cars[i].polite = random(3) > 0;                // 2 in 3 are polite
}

void startGame() {                               // Begin a new drive
  speed = 0;                                     // Standing still
  playerX = 0;                                   // Middle of the road
  distance = 0;                                  // Nothing driven yet
  curve = nextCurve = heading = 0;               // Straight road
  curveEnds = 800;                               // First bend after a while
  bonus = 0;                                     // No bonus yet
  passed = 0;                                    // No cars passed
  lives = 3;                                     // Full lives
  nitros = 3;                                    // Full nitro
  nextNitro = 10;                                // Next one after 10 cars
  nitroUntil = closeUntil = 0;                   // Nothing is running
  safeUntil = millis() + 1500;                   // Safe for a moment
  braking = false;                               // Brakes off
  normalLight = max(analogRead(LIGHT_PIN), 1);   // Learn the room's brightness
  for (int i = 0; i < CARS; i++) cars[i].z = 0;  // Forget the old cars
  for (int i = 0; i < CARS; i++) newCar(i);      // Send in new ones
  steer = 0;                                     // Wheel straight
  stage = 2;                                     // Drive!
  beep(880, 200);                                // Start signal
  lastFrame = millis();                          // Start the clock
}

void gameOver() {                                // No lives left
  best = max(best, getScore());                  // New record?
  for (int p = 500; p >= 100; p -= 50) {         // Slide the pitch down
    beep(p, 60);                                 // Sad note
    delay(70);                                   // Wait for it
  }
  delay(500);                                    // Think about your driving
  senseInputs();                                 // Update the button
  pressed = false;                               // Forget old presses
  stage = 0;                                     // Back to the menu
}

void crash() {                                   // You hit somebody
  lives--;                                       // Lose a life
  speed = 0;                                     // Full stop
  nitroUntil = 0;                                // Nitro off
  for (int i = 0; i < 6; i++) {                  // Crunch!
    digitalWrite(LED_PIN, i % 2 == 0);           // Flash the LED
    beep(random(80, 300), 50);                   // Crunchy noise
    delay(55);                                   // Wait for it
  }
  digitalWrite(LED_PIN, LOW);                    // LED off
  safeUntil = millis() + 2500;                   // Safe for 2.5 seconds
  lastFrame = millis();                          // Don't count the pause
  if (lives == 0) gameOver();                    // That was the last one
}

void honk() {                                    // Use the horn
  beep(420, 180);                                // Beep beep
  for (int i = CARS - 1; i >= 0; i--) {          // Start with the nearest car
    if (cars[i].z < 25 || cars[i].z > 300) continue;     // Too near or too far
    if (abs(cars[i].x - playerX) > 45) continue;         // Not in your way
    if (cars[i].polite) {                                // Does it listen?
      if (cars[i].lane == 0) cars[i].lane = random(2) * 2 - 1;  // Go to a side
      else cars[i].lane = 0;                             // Or to the middle
    }
    return;                                      // Only one car hears you
  }
}

void sortCars() {                                // Put the farthest car first
  for (int i = 0; i < CARS - 1; i++) {           // Compare each car...
    for (int j = i + 1; j < CARS; j++) {         // ...with all later ones
      if (cars[j].z > cars[i].z) {               // Wrong order?
        Car saved = cars[i];                     // Remember this one
        cars[i] = cars[j];                       // Swap, part 1
        cars[j] = saved;                         // Swap, part 2
      }
    }
  }
}

void drive(float dt) {                           // dt = seconds since last time
  // --- Speed ---
  int knob = analogRead(KNOB_PIN);               // Read the gas pedal
  if (KNOB_REVERSED) knob = 1023 - knob;         // Swap direction if needed
  float goal = (float)knob * TOP_SPEED / 1023;   // Speed the pedal asks for
  bool nitro = millis() < nitroUntil;            // Is nitro burning?
  if (nitro) goal = TOP_SPEED + 80;              // Nitro is much faster
  if (abs(playerX) > 105) goal = min(goal, 40);  // Grass slows you down

  long percent = 100L * analogRead(LIGHT_PIN) / normalLight;  // How bright?
  if (percent < DARK_PERCENT) braking = true;    // Covered: brake
  if (percent > DARK_PERCENT + 15) braking = false;  // Uncovered: release
  if (braking) goal = 0;                         // Brakes win

  float change = nitro ? 200 : 60;               // How quickly you speed up
  if (goal < speed) change = braking ? 220 : 80; // How quickly you slow down
  speed += constrain(goal - speed, -change * dt, change * dt);  // Do it

  digitalWrite(LED_PIN, braking || (nitro && millis() % 100 < 50));  // LED

  // --- Road ---
  float moved = speed * 1.5 * dt;                // How far you went
  distance += moved;                             // Add it up
  if (distance > curveEnds) {                    // Time for a new bend?
    nextCurve = random(-50, 51);                 // Pick one
    curveEnds = distance + random(400, 1200);    // And how long it lasts
  }
  curve += (nextCurve - curve) * min(dt, 1.0f);  // Bend the road slowly
  heading += curve * moved * 0.0005;             // Turn the mountains

  // --- Steering ---
  float grip = min(speed / 60, 1.5f);            // No steering when stopped
  playerX += steer * grip * 1.4 * dt;            // Steer
  playerX -= curve * speed * 0.008 * dt;         // Bends push you outwards
  playerX = constrain(playerX, -140, 140);       // Stay near the road

  // --- Traffic ---
  float closer = (speed - TRAFFIC_SPEED) * 1.5 * dt;  // How much you gain
  closer = min(closer, 30);                      // Never skip through a car
  if (closer < 0 && cars[CARS - 1].z > 400) closer = 0;  // Traffic waits

  for (int i = 0; i < CARS; i++) {               // Update every car
    Car &c = cars[i];                            // Call this one c
    c.z -= closer;                               // Move it
    float side = c.lane * LANE - c.x;            // Distance to its lane
    c.x += constrain(side, -90 * dt, 90 * dt);   // Slide towards it

    if (c.z > 130 && c.z < 350 && passed >= 10 && random(200) == 0) {
      c.lane = c.lane == 0 ? random(2) * 2 - 1 : 0;  // Surprise lane change
    }

    float gap = abs(c.x - playerX);              // Sideways distance to you
    if (c.z < 20 && c.z > -15 && gap < 40 && millis() > safeUntil) {  // Hit?
      crash();                                   // Ouch
      return;                                    // Skip the rest
    }
    if (c.z < -20) {                             // Did you pass it?
      passed++;                                  // Count it
      bonus += 10;                               // 10 points
      if (gap < 60 && millis() > safeUntil) {    // Was it very close?
        bonus += 25;                             // Extra points
        closeUntil = millis() + 800;             // Show the message
        beep(1200, 40);                          // Whoosh
      }
      if (passed >= nextNitro) {                 // Passed enough cars?
        nextNitro += 10;                         // Next one in 10 more
        nitros = min(nitros + 1, 5);             // Earn a nitro, 5 at most
      }
      newCar(i);                                 // Send it far ahead again
    }
  }
  sortCars();                                    // Keep farthest first
}

// ---------- DRAWING ----------

void bar(int x, int y, int w, int h) {           // A box that can leave the screen
  if (x < 0) { w += x; x = 0; }                  // Cut off the left part
  if (y < 0) { h += y; y = 0; }                  // Cut off the top part
  if (x + w > 128) w = 128 - x;                  // Cut off the right part
  if (y + h > 64) h = 64 - y;                    // Cut off the bottom part
  if (w > 0 && h > 0) oled.drawBox(x, y, w, h);  // Draw what is left
}

int roadMiddle(int d) {                          // Middle of the road at depth d
  long bend = 0;                                 // No bend at the bottom
  if (d < DEPTH) {                               // Further away...
    bend = (long)curve * (DEPTH - d) * (DEPTH - d) / (DEPTH * DEPTH);  // ...more
  }
  return 64 + bend - (long)playerX * 90 * d / (100L * DEPTH);  // Follow you
}

void drawRoad(int firstRow) {                    // Draw 8 rows of the road
  int offset = (long)distance % 80;              // Makes the stripes move
  for (int y = max(firstRow, HORIZON + 1); y < firstRow + 8; y++) {  // Each row
    int d = y - HORIZON;                         // Rows below the horizon
    int half = 90 * d / DEPTH;                   // Half the road's width
    int middle = roadMiddle(d);                  // Middle of the road
    int z = 60 * DEPTH / d - 60;                 // How far away this row is
    bool stripe = ((z + offset) / 40) % 2 == 0;  // Stripe or gap?
    int edge = 1 + d / (stripe ? 6 : 20);        // Bumpy road edge
    bar(middle - half - edge, y, edge, 1);       // Left edge
    bar(middle + half, y, edge, 1);              // Right edge
    if (stripe) {                                // Dashed lane lines
      int line = 1 + d / 20;                     // Thicker when nearer
      bar(middle - half / 3, y, line, 1);        // Left line
      bar(middle + half / 3, y, line, 1);        // Right line
    }
  }
}

void drawMountains() {                           // Bumpy skyline
  const byte tall[] = {2, 3, 5, 7, 8, 6, 4, 3, 2, 4, 6, 5, 3, 2, 1, 1};
  int slide = (int)heading;                      // How far it has turned
  for (int i = 0; i < 32; i++) {                 // 32 thin strips
    int h = tall[(i + slide) & 15];              // Height of this strip
    bar(i * 4, HORIZON - h, 4, h);               // Draw it
  }
}

void drawVehicle(int x, int bottom, int w, bool truck) {  // Seen from behind
  int h = truck ? w : w * 6 / 10;                // Trucks are taller
  int top = bottom - h;                          // Top edge
  oled.setDrawColor(0);                          // Dark pixels
  bar(x - w / 2 - 1, top - 1, w + 2, h + 2);     // Dark outline
  oled.setDrawColor(1);                          // Lit pixels
  if (truck) {                                   // Truck: one big box
    bar(x - w / 2, top, w, h - h / 8);           // The box
  } else {                                       // Car: roof and body
    bar(x - w / 3, top, w * 2 / 3, h / 2);       // Roof
    bar(x - w / 2, top + h / 2, w, h / 2 - h / 8);  // Body
  }
  bar(x - w / 2, bottom - h / 8 - 1, w / 5, h / 8 + 1);          // Left wheel
  bar(x + w / 2 - w / 5, bottom - h / 8 - 1, w / 5, h / 8 + 1);  // Right wheel
  if (w < 10) return;                            // Too small for details
  oled.setDrawColor(0);                          // Dark pixels
  if (truck) bar(x, top + 2, 1, h - h / 8 - 4);  // Truck doors
  else bar(x - w / 4, top + h / 8, w / 2, h / 4);  // Car window
  bar(x - w / 2 + 2, bottom - h / 3, w / 6, h / 8);          // Left light
  bar(x + w / 2 - 2 - w / 6, bottom - h / 3, w / 6, h / 8);  // Right light
  oled.setDrawColor(1);                          // Lit pixels
}

void drawPlayer() {                              // Your car
  bool blink = millis() < safeUntil && millis() / 100 % 2;  // Just crashed?
  if (blink) return;                             // Blink while safe
  int lean = steer / 25;                         // Lean into the turn
  drawVehicle(64 + lean, 61, 34, false);         // Draw the car
  oled.setDrawColor(0);                          // Dark pixels
  bar(57 + lean, 54, 14, 3);                     // Number plate
  oled.setDrawColor(1);                          // Lit pixels
  if (millis() < nitroUntil) {                   // Nitro flames
    int flame = 1 + millis() / 40 % 3;           // Flickering size
    bar(56 + lean, 61, 4, flame);                // Left flame
    bar(68 + lean, 61, 4, flame);                // Right flame
  }
}

void drawTraffic() {                             // All cars, and you
  bool drawnPlayer = false;                      // Not drawn yet
  for (int i = 0; i < CARS; i++) {               // Farthest first
    if (cars[i].z > 700) continue;               // Too far to see
    if (cars[i].z < 10 && !drawnPlayer) {        // This one is nearer than you?
      drawPlayer();                              // Then draw you first
      drawnPlayer = true;                        // Only once
    }
    float near = 60 / (cars[i].z + 60);          // 1 = right here, 0 = far away
    int d = DEPTH * near;                        // Rows below the horizon
    int x = roadMiddle(d) + cars[i].x * 0.9 * near;  // Place on the road
    drawVehicle(x, HORIZON + d, max((int)(44 * near), 3), cars[i].truck);
  }
  if (!drawnPlayer) drawPlayer();                // You are the nearest
}

void drawTopLine() {                             // Speed, score, nitro, lives
  oled.setFont(u8g2_font_5x7_tr);                // Small font
  oled.setCursor(0, 7);                          // Top left
  oled.print((int)speed);                        // Speed
  oled.print(F("km/h"));                         // Unit
  oled.setCursor(44, 7);                         // Top middle
  oled.print(getScore());                        // Score
  oled.setCursor(82, 7);                         // Further right
  oled.print('N');                               // N for nitro
  oled.print(nitros);                            // Boosts left
  for (int i = 0; i < lives; i++) {              // One small car per life
    bar(103 + i * 9, 1, 4, 3);                   // Roof
    bar(101 + i * 9, 3, 7, 3);                   // Body
  }
}

void drawDriving() {                             // The whole driving picture
  oled.firstPage();                              // Start drawing in strips
  do {                                           // Repeat for each strip
    senseInputs();                               // Keep watching and listening
    int row = oled.getBufferCurrTileRow() * 8;   // Top row of this strip
    oled.setDrawColor(1);                        // Lit pixels
    if (row <= HORIZON) drawMountains();         // Only where needed
    drawRoad(row);                               // Road rows in this strip
    drawTraffic();                               // Cars on top of the road
    oled.setDrawColor(0);                        // Dark pixels
    bar(0, 0, 128, 8);                           // Clear the top line
    oled.setDrawColor(1);                        // Lit pixels
    drawTopLine();                               // Numbers
    if (millis() < closeUntil) {                 // Near miss?
      oled.setDrawColor(0);                      // Dark pixels
      bar(36, 10, 56, 10);                       // Clear a space
      oled.setDrawColor(1);                      // Lit pixels
      oled.setCursor(39, 18);                    // In that space
      oled.print(F("CLOSE! +25"));               // Praise
    }
  } while (oled.nextPage());                     // Until all strips are done
}

void drawMenu() {                                // Start and setup screens
  oled.firstPage();                              // Start drawing in strips
  do {                                           // Repeat for each strip
    senseInputs();                               // Watch the button
    oled.setDrawColor(1);                        // Lit pixels
    oled.setFont(u8g2_font_6x10_tr);             // Readable font
    oled.setCursor(19, 10);                      // Top
    oled.print(F("TRAFFIC  RACER"));             // Title
    oled.drawLine(0, 13, 127, 13);               // Underline
    oled.setCursor(4, 27);                       // Line 1
    if (tiltAddress == 0) {                      // No sensor?
      oled.print(F("No tilt sensor!"));          // Say so
    } else if (stage == 0) {                     // First step
      oled.print(F("Score "));                   // Label
      oled.print(getScore());                    // Last score
      oled.setCursor(4, 38);                     // Line 2
      oled.print(F("Best  "));                   // Label
      oled.print(best);                          // Best score
      oled.setCursor(4, 51);                     // Line 3
      oled.print(F("Hold it level,"));           // Instruction
      oled.setCursor(4, 62);                     // Line 4
      oled.print(F("press the button"));         // Instruction
    } else {                                     // Second step
      oled.print(F("Now tilt it LEFT"));         // Instruction
      oled.setCursor(4, 38);                     // Line 2
      oled.print(F("like a wheel,"));            // Instruction
      oled.setCursor(4, 49);                     // Line 3
      oled.print(F("hold it there and"));        // Instruction
      oled.setCursor(4, 60);                     // Line 4
      oled.print(F("press the button"));         // Instruction
    }
  } while (oled.nextPage());                     // Until all strips are done
}

// ---------- MAIN PROGRAM ----------

void setup() {                                   // Runs once at the start
  pinMode(BUZZER_PIN, OUTPUT);                   // Buzzer sends sound out
  pinMode(LED_PIN, OUTPUT);                      // LED sends light out
  pinMode(BUTTON_PIN, INPUT);                    // Button is listened to
  oled.begin();                                  // Start the screen and I2C
  findTilt();                                    // Find the tilt sensor
}

void loop() {                                    // Runs forever
  if (stage < 2) {                               // In the menu?
    drawMenu();                                  // Show it
    if (tiltAddress == 0) {                      // Sensor missing?
      findTilt();                                // Try again
      return;                                    // Start the loop again
    }
    if (!wasPressed()) return;                   // Wait for the button
    readTilt();                                  // How is it held?
    if (stage == 0) {                            // Held level
      for (int i = 0; i < 3; i++) level[i] = tilt[i];  // Remember level
      randomSeed(micros());                      // Your timing shuffles traffic
      if (knowsLeft) startGame();                // Already set up: drive
      else stage = 1;                            // Otherwise learn left
      beep(600, 60);                             // Click
    } else if (learnLeft()) {                    // Tilted far enough?
      knowsLeft = true;                          // Learned it
      startGame();                               // Drive!
    } else {                                     // Not tilted enough
      beep(200, 150);                            // Wrong: try again
    }
    return;                                      // Skip the driving part
  }

  unsigned long now = millis();                  // What time is it?
  float dt = min((now - lastFrame) / 1000.0f, 0.2f);  // Seconds since last time
  lastFrame = now;                               // Remember for next time

  readSteering();                                // Tilt
  if (wasPressed()) honk();                      // Horn
  if (heardClap() && nitros > 0 && now > nitroUntil) {  // Nitro?
    nitros--;                                    // Use one up
    nitroUntil = now + 2000;                     // Burn for 2 seconds
    beep(1500, 150);                             // Whoosh
  }

  drive(dt);                                     // Move everything
  if (stage == 2) drawDriving();                 // Show the result
}
