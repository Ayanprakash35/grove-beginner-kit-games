// DEVICE: Seeed Grove Beginner Kit   |   Arduino IDE board: Arduino Uno
//
// FRIDGE GREMLIN, now with a face.
// Library to install: U8g2 (by oliver)

#include <Wire.h>      // Lets the board talk to I2C parts (comes with Arduino)
#include <U8g2lib.h>   // Draws pictures and text on the OLED

// The OLED. The "_1_" version uses very little memory, which the Uno needs.
U8G2_SSD1306_128X64_NONAME_1_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);

const int KNOB_PIN = A0;      // Knob: how violently the gremlin shakes
const int LIGHT_PIN = A6;     // Light sensor: wakes the gremlin
const int LED_PIN = 4;        // LED: flashes with the noises
const int BUZZER_PIN = 5;     // Buzzer: the gremlin's voice
const int BUTTON_PIN = 6;     // Button: poke the gremlin

const int WAKE_LEVEL = 200;   // Brighter than this wakes it
const int SLEEP_LEVEL = 100;  // Darker than this sends it to sleep
const bool FLIP_SCREEN = true;  // Upside down? Change true to false

// Each scene is one picture the gremlin can show
const int SLEEPING = 0;       // Closed eyes and Zzz
const int ANGRY = 1;          // Angry face with an insult
const int POKED = 2;          // Shocked face
const int EYEBALL = 3;        // One giant staring eye
const int FAKE_ERROR = 4;     // A fake computer crash
const int STATIC_TV = 5;      // Broken TV static
const int STATS = 6;          // Very serious gremlin statistics

const int angryTune[] = {880, 440, 932, 415, 988, 392, 200, 150};  // Tantrum
const int byeTune[] = {392, 523, 659};                             // Goodbye

bool awake = false;           // The gremlin starts asleep
int timesWoken = 0;           // Counts how often you have bothered it

// ---------- DRAWING ----------

void printInsult(int number) {            // Print one insult, picked by number
  switch (number) {                       // Jump to the matching line
    case 0: oled.print(F("CLOSE THE DOOR!!")); break;
    case 1: oled.print(F("I LICKED THE CHEESE")); break;
    case 2: oled.print(F("PUT IT BACK.")); break;
    case 3: oled.print(F("SNACKS ARE MINE")); break;
    case 4: oled.print(F("YOU AGAIN?!")); break;
    case 5: oled.print(F("I KNOW YOUR WIFI")); break;
    case 6: oled.print(F("PAY THE CHEESE TAX")); break;
    default: oled.print(F("I LIVE HERE NOW")); break;
  }
}

void drawAngryFace(int x, int y, int look, int insult) {  // x and y shake it
  for (int side = -1; side <= 1; side += 2) {     // Do the left eye, then right
    int eyeX = 64 + side * 24 + x;                // Middle of this eye
    oled.setDrawColor(1);                         // Draw with lit pixels
    oled.drawDisc(eyeX, 21 + y, 11);              // White of the eye
    oled.setDrawColor(0);                         // Draw with dark pixels
    oled.drawDisc(eyeX + look, 24 + y, 3);        // Pupil
    oled.drawTriangle(eyeX - side * 14, 20 + y,   // Cut the eye at a slant...
                      eyeX + side * 14, 7 + y,    // ...so that it...
                      eyeX - side * 14, 5 + y);   // ...looks furious
    oled.setDrawColor(1);                         // Back to lit pixels
    for (int i = 0; i < 4; i++) {                 // 4 lines make a thick eyebrow
      oled.drawLine(eyeX - side * 14, 15 + y + i, eyeX + side * 14, 3 + y + i);
    }
  }
  oled.drawBox(40 + x, 37 + y, 48, 13);           // Mouth
  oled.setDrawColor(0);                           // Cut teeth out of the mouth
  for (int i = 0; i < 6; i++) {                   // 6 gaps between the fangs
    int toothX = 40 + i * 8 + x;                  // Where this gap starts
    oled.drawTriangle(toothX, 43 + y, toothX + 8, 43 + y, toothX + 4, 49 + y);
  }
  oled.setDrawColor(1);                           // Back to lit pixels
  oled.setCursor(8, 63);                          // Bottom of the screen
  printInsult(insult);                            // Write the insult
}

void drawSleeping(int step) {                     // step makes the Zzz float
  oled.drawLine(28, 30, 50, 30);                  // Closed left eye
  oled.drawLine(28, 31, 50, 31);                  // Make it thicker
  oled.drawLine(78, 30, 100, 30);                 // Closed right eye
  oled.drawLine(78, 31, 100, 31);                 // Make it thicker
  oled.drawCircle(64, 44, 3 + step);              // Snoring mouth
  oled.drawStr(104, 22 - step * 2, "z");          // Little z
  oled.drawStr(112, 14 - step * 2, "Z");          // Big Z
  oled.setCursor(0, 63);                          // Bottom of the screen
  oled.print(F("do not open"));                   // A fair warning
}

void drawPoked() {                                // Shocked face
  oled.drawCircle(40, 22, 13);                    // Left eye
  oled.drawCircle(88, 22, 13);                    // Right eye
  oled.drawDisc(40, 22, 2);                       // Tiny left pupil
  oled.drawDisc(88, 22, 2);                       // Tiny right pupil
  oled.drawDisc(64, 43, 7);                       // Big open mouth
  oled.setCursor(8, 63);                          // Bottom of the screen
  oled.print(F("DID YOU JUST POKE ME"));          // Outrage
}

void drawEyeball(int look) {                      // look moves the pupil
  oled.drawFilledEllipse(64, 32, 60, 30);         // Giant eye
  oled.setDrawColor(0);                           // Dark pixels
  oled.drawDisc(64 + look * 5, 32, 17);           // Giant pupil
  oled.setDrawColor(1);                           // Lit pixels
  oled.drawDisc(58 + look * 5, 25, 4);            // Shiny spot
}

void drawFakeError() {                            // Pretend to crash
  oled.drawFrame(0, 0, 128, 64);                  // Window border
  oled.drawBox(0, 0, 128, 13);                    // Title bar
  oled.setDrawColor(0);                           // Dark text on the bar
  oled.setCursor(4, 10);                          // Inside the title bar
  oled.print(F("FATAL ERROR"));                   // Title
  oled.setDrawColor(1);                           // Lit text again
  oled.setCursor(6, 27);                          // First line
  oled.print(F("HUMAN.EXE is hungry"));           // The problem
  oled.setCursor(6, 40);                          // Second line
  oled.print(F("Delete human?"));                 // The solution
  oled.setCursor(18, 57);                         // Third line
  oled.print(F("[YES]    [YES]"));                // Your options
}

void drawStatic(int seed) {                       // Fill the screen with fuzz
  unsigned int fuzz = seed;                       // Same start, same fuzz
  for (int i = 0; i < 250; i++) {                 // 250 bits of fuzz
    fuzz = fuzz * 25173u + 13849u;                // Scramble the number
    oled.drawBox((fuzz >> 8) & 127, (fuzz >> 2) & 63, 3, 1);  // Draw a speck
  }
}

void drawStats(int bites) {                       // Important data
  oled.setCursor(0, 10);                          // Line 1
  oled.print(F("GREMLIN REPORT"));                // Heading
  oled.drawLine(0, 13, 127, 13);                  // Underline
  oled.setCursor(0, 27);                          // Line 2
  oled.print(F("Times woken: "));                 // Label
  oled.print(timesWoken);                         // This number is real
  oled.setCursor(0, 41);                          // Line 3
  oled.print(F("Cheese bitten: "));               // Label
  oled.print(bites);                              // This number is a lie
  oled.setCursor(0, 55);                          // Line 4
  oled.print(F("Regret: 0%"));                    // Accurate
}

void show(int scene, int number) {     // Put one scene on the screen
  int shake = map(analogRead(KNOB_PIN), 0, 1023, 0, 6);  // Knob sets the shake
  int x = random(-shake, shake + 1);   // Random sideways shake
  int y = random(-shake, shake + 1) / 2;  // Smaller up and down shake
  int look = random(-4, 5);            // Random direction to stare
  int fuzz = random(1, 30000);         // Random start for the TV static

  oled.firstPage();                    // Start drawing (done in 8 strips)
  do {                                 // Repeat the picture for each strip
    oled.setDrawColor(1);              // Always start with lit pixels
    if (scene == SLEEPING) drawSleeping(number);
    if (scene == ANGRY) drawAngryFace(x, y, look, number);
    if (scene == POKED) drawPoked();
    if (scene == EYEBALL) drawEyeball(look);
    if (scene == FAKE_ERROR) drawFakeError();
    if (scene == STATIC_TV) drawStatic(fuzz);
    if (scene == STATS) drawStats(number);
  } while (oled.nextPage());           // Go on until all strips are done
}

// ---------- NOISES ----------

void playNote(int pitch, int time) {   // Play one note and flash the LED
  digitalWrite(LED_PIN, HIGH);         // LED on
  tone(BUZZER_PIN, pitch);             // Start the note
  delay(time);                         // Hold it
  noTone(BUZZER_PIN);                  // Stop the note
  digitalWrite(LED_PIN, LOW);          // LED off
}

// ---------- THINGS THE GREMLIN DOES ----------

void tantrum() {                       // Happens when light wakes it
  int insult = random(8);              // Pick one insult
  for (int i = 0; i < 8; i++) {        // Go through the 8 angry notes
    show(ANGRY, insult);               // Redraw, so the face shakes
    playNote(angryTune[i], 100);       // Scream
  }
}

void getPoked() {                      // Happens when you press the button
  show(POKED, 0);                      // Shocked face
  for (int p = 400; p < 2000; p += 100) {  // Slide the pitch upwards
    playNote(p, 15);                   // Squeal
  }
  delay(700);                          // Stare at you in disbelief
  if (awake) tantrum();                // Then get even angrier
}

void doRandomThing() {                 // Happens while the light stays on
  int choice = random(10);             // Roll a 10-sided dice, 0 to 9

  if (choice < 5) {                    // 0 to 4: grumble (half the time)
    show(ANGRY, random(8));            // New insult
    playNote(random(80, 160), 80);     // Low grumble
  } else if (choice < 7) {             // 5 or 6: giant eyeball
    for (int i = 0; i < 4; i++) {      // Look around 4 times
      show(EYEBALL, 0);                // Eye moves somewhere new
      delay(250);                      // Hold the stare
    }
  } else if (choice == 7) {            // 7: fake crash
    show(FAKE_ERROR, 0);               // Error window
    playNote(200, 300);                // Error buzz
    delay(1200);                       // Time to read it
  } else if (choice == 8) {            // 8: broken TV
    for (int i = 0; i < 6; i++) {      // 6 frames of static
      show(STATIC_TV, 0);              // New fuzz
      playNote(random(100, 3000), 20); // Random bleep
    }
  } else {                             // 9: statistics
    show(STATS, random(100, 9999));    // Made-up cheese number
    delay(1500);                       // Time to read it
  }
}

// ---------- MAIN PROGRAM ----------

void setup() {                         // Runs once at the start
  pinMode(BUZZER_PIN, OUTPUT);         // Buzzer sends sound out
  pinMode(LED_PIN, OUTPUT);            // LED sends light out
  pinMode(BUTTON_PIN, INPUT);          // Button is listened to
  Serial.begin(9600);                  // Start messages to the computer
  randomSeed(analogRead(A3));          // Use electrical noise for randomness
  oled.begin();                        // Start the screen
  oled.setFlipMode(FLIP_SCREEN);       // Turn the picture the right way up
  oled.setFont(u8g2_font_6x10_tr);     // Choose a small, readable font
}

void loop() {                          // Runs forever
  int light = analogRead(LIGHT_PIN);   // Measure the light
  Serial.println(light);               // Show it in Serial Monitor

  if (digitalRead(BUTTON_PIN) == HIGH) {         // Button pressed?
    getPoked();                                  // How dare you
  } else if (!awake && light > WAKE_LEVEL) {     // Asleep, and light appears?
    awake = true;                                // Wake up
    timesWoken++;                                // Add 1 to the grudge list
    tantrum();                                   // Lose it
  } else if (awake && light < SLEEP_LEVEL) {     // Awake, and dark again?
    awake = false;                               // Go to sleep
    show(SLEEPING, 0);                           // Close its eyes
    for (int i = 0; i < 3; i++) {                // 3 goodbye notes
      playNote(byeTune[i], 150);                 // Smug little tune
    }
  } else if (awake) {                            // Still awake?
    doRandomThing();                             // Be weird
    delay(300);                                  // Short breather
  } else {                                       // Still asleep?
    show(SLEEPING, (millis() / 500) % 4);        // Snore
  }
}
