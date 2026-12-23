// DEVICE: Seeed Grove Beginner Kit   |   Arduino IDE board: Arduino Uno
//
// DESK GREMLIN: a tiny, rude friend for your desk.
// Library to install: U8g2 (by oliver)
//
// Tap the button  = pet it (calms it down)
// Hold the button = poke it (makes it furious)
// Clap or shout   = startle it (makes it more annoyed)
// Turn the knob   = change how easily noise bothers it
// Lights off      = it goes to sleep

#include <Wire.h>      // Lets the board talk to I2C parts (comes with Arduino)
#include <U8g2lib.h>   // Draws pictures and text on the OLED

// The OLED. The "_1_" version uses very little memory, which the Uno needs.
U8G2_SSD1306_128X64_NONAME_1_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);

// ---------- PINS ----------
const int KNOB_PIN = A0;      // Knob
const int SOUND_PIN = A2;     // Sound sensor
const int LIGHT_PIN = A6;     // Light sensor
const int LED_PIN = 4;        // LED
const int BUZZER_PIN = 5;     // Buzzer
const int BUTTON_PIN = 6;     // Button

// ---------- NUMBERS TO PLAY WITH ----------
const bool BUZZER_ON = true;      // Change to false for a silent gremlin
const bool FLIP_SCREEN = true;    // Upside down? Change true to false
const int DARK_LEVEL = 60;        // Darker than this: it falls asleep
const int WAKE_LEVEL = 120;       // Brighter than this: it wakes up
const int HOLD_TIME = 700;        // Holding this long (ms) counts as a poke
const unsigned long CALM_TIME = 8000;       // Forgives you 1 point every 8 s
const unsigned long WATER_TIME = 2700000;   // Water reminder every 45 minutes

// ---------- SCENES: each one is a picture ----------
const int CALM = 0;           // Relaxed, slightly smug
const int GRUMPY = 1;         // Half-closed eyes
const int ANGRY = 2;          // Full rage
const int HAPPY = 3;          // Being petted
const int SHOCKED = 4;        // Heard a noise or got poked
const int SLEEPING = 5;       // Lights are off
const int EYEBALL = 6;        // One giant staring eye
const int FAKE_ERROR = 7;     // A fake computer crash
const int STATIC_TV = 8;      // Broken TV static
const int STATS = 9;          // Its record of your behaviour
const int WATER = 10;         // Rude health advice

// ---------- THINGS IT REMEMBERS ----------
int annoyance = 0;                  // 0 is calm, 10 is maximum rage
bool asleep = false;                // Is it sleeping?
int pets = 0;                       // How many times you petted it
int pokes = 0;                      // How many times you poked it
int noises = 0;                     // How many loud noises it heard
int caption = 0;                    // Which line it is saying now
unsigned long happyUntil = 0;       // It looks happy until this time
unsigned long deafUntil = 0;        // Ignores sound until this time
unsigned long lastCalm = 0;         // When it last forgave you a bit
unsigned long lastWater = 0;        // When it last mentioned water
unsigned long nextFace = 0;         // When to redraw the face
unsigned long nextCaption = 0;      // When to say something new
unsigned long nextNonsense = 15000; // When to do something random

// ---------- WORDS ----------

void sayCalm(int n) {                     // Lines for a good mood
  if (n == 0) oled.print(F("sup, human"));
  if (n == 1) oled.print(F("work harder"));
  if (n == 2) oled.print(F("i ate your eraser"));
  if (n == 3) oled.print(F("is that homework?"));
  if (n == 4) oled.print(F("nice typing. NOT."));
  if (n == 5) oled.print(F("got any snacks?"));
}

void sayGrumpy(int n) {                   // Lines for a bad mood
  if (n == 0) oled.print(F("ugh. you."));
  if (n == 1) oled.print(F("too loud."));
  if (n == 2) oled.print(F("i need a snack"));
  if (n == 3) oled.print(F("don't test me"));
  if (n == 4) oled.print(F("do you mind?"));
  if (n == 5) oled.print(F("pet me. or else."));
}

void sayAngry(int n) {                    // Lines for pure rage
  if (n == 0) oled.print(F("I WILL BITE YOU"));
  if (n == 1) oled.print(F("THIS IS MY DESK"));
  if (n == 2) oled.print(F("I KNOW YOUR WIFI"));
  if (n == 3) oled.print(F("PAY THE CHEESE TAX"));
  if (n == 4) oled.print(F("SILENCE, HUMAN!!"));
  if (n == 5) oled.print(F("DELETING HOMEWORK"));
}

// ---------- DRAWING ----------

void drawCalm(int look, bool blink) {             // Relaxed face
  for (int eyeX = 40; eyeX <= 88; eyeX += 48) {   // Left eye, then right eye
    if (blink) {                                  // If it is blinking...
      oled.drawBox(eyeX - 11, 22, 23, 2);         // ...draw a closed eye
    } else {                                      // Otherwise...
      oled.drawDisc(eyeX, 22, 11);                // White of the eye
      oled.setDrawColor(0);                       // Dark pixels
      oled.drawDisc(eyeX + look, 23, 4);          // Pupil
      oled.setDrawColor(1);                       // Lit pixels
    }
  }
  oled.drawBox(48, 42, 32, 2);                    // Mouth
  oled.drawTriangle(52, 43, 59, 43, 55, 50);      // One little fang
  oled.setCursor(4, 63);                          // Bottom of the screen
  sayCalm(caption);                               // Say something smug
}

void drawGrumpy(int look) {                       // Unimpressed face
  for (int eyeX = 40; eyeX <= 88; eyeX += 48) {   // Left eye, then right eye
    oled.drawDisc(eyeX, 22, 11);                  // White of the eye
    oled.setDrawColor(0);                         // Dark pixels
    oled.drawBox(eyeX - 12, 10, 25, 12);          // Hide the top half
    oled.drawDisc(eyeX + look, 26, 3);            // Pupil
    oled.setDrawColor(1);                         // Lit pixels
    oled.drawBox(eyeX - 13, 19, 27, 3);           // Heavy eyelid
  }
  oled.drawLine(48, 48, 56, 43);                  // Wobbly frown, part 1
  oled.drawLine(56, 43, 72, 43);                  // Wobbly frown, part 2
  oled.drawLine(72, 43, 80, 48);                  // Wobbly frown, part 3
  oled.setCursor(4, 63);                          // Bottom of the screen
  sayGrumpy(caption);                             // Complain
}

void drawAngry(int x, int y, int look) {          // x and y make it shake
  for (int side = -1; side <= 1; side += 2) {     // Left eye, then right eye
    int eyeX = 64 + side * 24 + x;                // Middle of this eye
    oled.drawDisc(eyeX, 21 + y, 11);              // White of the eye
    oled.setDrawColor(0);                         // Dark pixels
    oled.drawDisc(eyeX + look, 24 + y, 3);        // Pupil
    oled.drawTriangle(eyeX - side * 14, 20 + y,   // Cut the eye at a slant...
                      eyeX + side * 14, 7 + y,    // ...so that it...
                      eyeX - side * 14, 5 + y);   // ...looks furious
    oled.setDrawColor(1);                         // Lit pixels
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
  oled.setDrawColor(1);                           // Lit pixels
  oled.setCursor(4, 63);                          // Bottom of the screen
  sayAngry(caption);                              // Threaten you
}

void drawHeart(int x, int y) {                    // One small heart
  oled.drawDisc(x - 3, y, 3);                     // Left bump
  oled.drawDisc(x + 3, y, 3);                     // Right bump
  oled.drawTriangle(x - 7, y + 1, x + 7, y + 1, x, y + 9);  // Pointy bottom
}

void drawHappy(int step) {                        // step makes hearts float
  for (int eyeX = 40; eyeX <= 88; eyeX += 48) {   // Left eye, then right eye
    for (int i = 0; i < 3; i++) {                 // 3 lines make it thicker
      oled.drawLine(eyeX - 10, 27 + i, eyeX, 17 + i);  // Up...
      oled.drawLine(eyeX, 17 + i, eyeX + 10, 27 + i);  // ...and down: ^
    }
  }
  oled.drawDisc(64, 38, 9, U8G2_DRAW_LOWER_LEFT | U8G2_DRAW_LOWER_RIGHT);  // Grin
  drawHeart(12, 24 - step * 4);                   // Left heart
  drawHeart(115, 12 + step * 4);                  // Right heart
  oled.setCursor(4, 63);                          // Bottom of the screen
  oled.print(F("...ok that's nice"));             // It has feelings
}

void drawShocked(int reason) {                    // 0 = noise, 1 = poke
  oled.drawCircle(40, 22, 13);                    // Left eye
  oled.drawCircle(88, 22, 13);                    // Right eye
  oled.drawDisc(40, 22, 2);                       // Tiny left pupil
  oled.drawDisc(88, 22, 2);                       // Tiny right pupil
  oled.drawDisc(64, 43, 7);                       // Big open mouth
  oled.setCursor(4, 63);                          // Bottom of the screen
  if (reason == 0) oled.print(F("WHAT WAS THAT?!"));     // It heard you
  if (reason == 1) oled.print(F("DID YOU POKE ME?!"));   // It felt that
}

void drawSleeping(int step) {                     // step makes the Zzz float
  oled.drawBox(28, 30, 23, 2);                    // Closed left eye
  oled.drawBox(78, 30, 23, 2);                    // Closed right eye
  oled.drawCircle(64, 44, 3 + step);              // Snoring mouth
  oled.drawStr(104, 22 - step * 2, "z");          // Little z
  oled.drawStr(112, 14 - step * 2, "Z");          // Big Z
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
  oled.print(F("HUMAN.EXE is lazy"));             // The problem
  oled.setCursor(6, 40);                          // Second line
  oled.print(F("Delete human?"));                 // The solution
  oled.setCursor(18, 57);                         // Third line
  oled.print(F("[YES]    [YES]"));                // Your options
}

void drawStatic(unsigned int fuzz) {              // Fill the screen with fuzz
  for (int i = 0; i < 250; i++) {                 // 250 bits of fuzz
    fuzz = fuzz * 25173u + 13849u;                // Scramble the number
    oled.drawBox((fuzz >> 8) & 127, (fuzz >> 2) & 63, 3, 1);  // Draw a speck
  }
}

void drawStats() {                                // These numbers are real
  oled.setCursor(0, 10);                          // Line 1
  oled.print(F("HUMAN REPORT CARD"));             // Heading
  oled.drawLine(0, 13, 127, 13);                  // Underline
  oled.setCursor(0, 26);                          // Line 2
  oled.print(F("Pets:   "));                      // Label
  oled.print(pets);                               // Number of pets
  oled.setCursor(0, 38);                          // Line 3
  oled.print(F("Pokes:  "));                      // Label
  oled.print(pokes);                              // Number of pokes
  oled.setCursor(0, 50);                          // Line 4
  oled.print(F("Noises: "));                      // Label
  oled.print(noises);                             // Number of noises
  oled.setCursor(0, 63);                          // Line 5
  if (pets > pokes) oled.print(F("Grade: C+"));   // Good behaviour
  else oled.print(F("Grade: F. SEE ME."));        // Bad behaviour
}

void drawWater() {                                // Rude health advice
  oled.drawFrame(4, 14, 26, 38);                  // A glass
  oled.drawBox(6, 28, 22, 22);                    // The water in it
  oled.setCursor(40, 22);                         // Line 1
  oled.print(F("DRINK WATER"));                   // Good advice
  oled.setCursor(40, 38);                         // Line 2
  oled.print(F("YOU CRUSTY"));                    // Rude...
  oled.setCursor(40, 54);                         // Line 3
  oled.print(F("RAISIN"));                        // ...but caring
}

void show(int scene, int number) {     // Put one scene on the screen
  int x = random(-annoyance, annoyance + 1) / 2;  // Angrier means more shaking
  int y = random(-annoyance, annoyance + 1) / 4;  // Smaller up and down shake
  int look = random(-4, 5);            // Random direction to stare
  bool blink = random(6) == 0;         // Blink about 1 time in 6
  unsigned int fuzz = random(1, 30000);  // Random start for the TV static

  oled.firstPage();                    // Start drawing (done in 8 strips)
  do {                                 // Repeat the picture for each strip
    oled.setDrawColor(1);              // Always start with lit pixels
    if (scene == CALM) drawCalm(look, blink);
    if (scene == GRUMPY) drawGrumpy(look);
    if (scene == ANGRY) drawAngry(x, y, look);
    if (scene == HAPPY) drawHappy(number);
    if (scene == SHOCKED) drawShocked(number);
    if (scene == SLEEPING) drawSleeping(number);
    if (scene == EYEBALL) drawEyeball(look);
    if (scene == FAKE_ERROR) drawFakeError();
    if (scene == STATIC_TV) drawStatic(fuzz);
    if (scene == STATS) drawStats();
    if (scene == WATER) drawWater();
  } while (oled.nextPage());           // Go on until all strips are done
}

// ---------- SENSES, LED AND VOICE ----------

int getMood() {                        // Turn annoyance into a mood
  if (millis() < happyUntil) return HAPPY;  // Just been petted
  if (annoyance >= 6) return ANGRY;    // 6 to 10
  if (annoyance >= 3) return GRUMPY;   // 3 to 5
  return CALM;                         // 0 to 2
}

void annoy(int amount) {               // Raise or lower the annoyance
  annoyance = constrain(annoyance + amount, 0, 10);  // Keep it 0 to 10
  lastCalm = millis();                 // Restart the forgiveness timer
}

void updateLed() {                     // Each mood has its own blink
  unsigned long now = millis();        // What time is it?
  int mood = getMood();                // How does it feel?
  bool on = false;                     // Start by assuming LED off
  if (asleep) on = false;              // Asleep: off
  else if (mood == HAPPY) on = now % 800 < 100 || (now % 800 > 200 && now % 800 < 300);  // Heartbeat
  else if (mood == ANGRY) on = now % 120 < 60;    // Angry: frantic flicker
  else if (mood == GRUMPY) on = now % 1000 < 500; // Grumpy: steady blink
  else on = now % 3000 < 80;           // Calm: tiny blip every 3 seconds
  digitalWrite(LED_PIN, on ? HIGH : LOW);  // Switch the LED
}

int listen() {                         // Measure how loud the room is
  int lowest = 1023;                   // Quietest reading so far
  int highest = 0;                     // Loudest reading so far
  unsigned long start = millis();      // Remember when we started
  while (millis() - start < 30) {      // Listen for 30 ms
    int sound = analogRead(SOUND_PIN); // Take one reading
    lowest = min(lowest, sound);       // Keep the lowest
    highest = max(highest, sound);     // Keep the highest
    updateLed();                       // Keep the LED blinking meanwhile
  }
  return highest - lowest;             // Bigger difference means louder
}

void playNote(int pitch, int time) {   // Play one note and flash the LED
  digitalWrite(LED_PIN, HIGH);         // LED on
  if (BUZZER_ON) tone(BUZZER_PIN, pitch);  // Start the note
  delay(time);                         // Hold it
  noTone(BUZZER_PIN);                  // Stop the note
  digitalWrite(LED_PIN, LOW);          // LED off
  deafUntil = millis() + 400;          // Don't get scared of its own voice
}

// ---------- REACTIONS ----------

void tantrum() {                       // Full meltdown
  const int notes[] = {880, 440, 932, 415, 988, 392, 200, 150};  // Screaming
  caption = random(6);                 // Pick a threat
  for (int i = 0; i < 8; i++) {        // Go through all 8 notes
    show(ANGRY, 0);                    // Redraw, so the face shakes
    playNote(notes[i], 90);            // Scream
  }
}

void getPetted() {                     // You tapped the button
  pets++;                              // Remember this kindness
  annoy(-3);                           // Calm down a lot
  happyUntil = millis() + 3000;        // Look happy for 3 seconds
  for (int i = 0; i < 4; i++) {        // 4 steps of floating hearts
    show(HAPPY, i);                    // Move the hearts
    playNote(i % 2 ? 784 : 659, 60);   // Happy chirp
  }
}

void getPoked() {                      // You held the button
  pokes++;                             // Remember this crime
  annoy(6);                            // Straight to furious
  happyUntil = 0;                      // Stop being happy
  show(SHOCKED, 1);                    // Shocked face
  for (int p = 400; p < 2000; p += 100) playNote(p, 15);  // Rising squeal
  delay(400);                          // Stare in disbelief
  tantrum();                           // Lose it
}

void hearNoise() {                     // It heard something loud
  noises++;                            // Remember this too
  annoy(2);                            // Get more annoyed
  happyUntil = 0;                      // Stop being happy
  show(SHOCKED, 0);                    // Shocked face
  playNote(1200, 60);                  // Yelp
  delay(700);                          // Look around nervously
  deafUntil = millis() + 400;          // Ignore echoes for a moment
  if (annoyance >= 6) tantrum();       // Too much noise: meltdown
}

void checkButton() {                   // Tap or hold?
  if (digitalRead(BUTTON_PIN) == LOW) return;  // Not pressed: nothing to do
  unsigned long start = millis();      // Remember when the press began
  while (digitalRead(BUTTON_PIN) == HIGH) {    // While it is held down...
    if (millis() - start > HOLD_TIME) {        // ...held for long enough?
      getPoked();                              // That is a poke
      while (digitalRead(BUTTON_PIN) == HIGH) {}  // Wait until you let go
      delay(50);                               // Ignore the button's bounces
      return;                                  // Done
    }
  }
  if (millis() - start > 20) getPetted();      // Quick tap: that is a pet
}

void doNonsense() {                    // Something random now and then
  int choice = random(4);              // Pick 0, 1, 2 or 3
  if (choice == 0) {                   // 0: giant eyeball
    for (int i = 0; i < 6; i++) {      // Look around 6 times
      show(EYEBALL, 0);                // Eye moves somewhere new
      delay(300);                      // Hold the stare
    }
  } else if (choice == 1) {            // 1: fake crash
    show(FAKE_ERROR, 0);               // Error window
    playNote(200, 250);                // Error buzz
    delay(2000);                       // Time to read it
  } else if (choice == 2) {            // 2: broken TV
    for (int i = 0; i < 8; i++) {      // 8 frames of static
      show(STATIC_TV, 0);              // New fuzz
      playNote(random(100, 2000), 10); // Tiny random bleep
    }
  } else {                             // 3: your report card
    show(STATS, 0);                    // Show the numbers
    delay(3000);                       // Time to read it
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
  checkButton();                       // Is somebody touching it?

  int loudness = listen();             // How noisy is the room?
  int light = analogRead(LIGHT_PIN);   // How bright is the room?
  int limit = map(analogRead(KNOB_PIN), 0, 1023, 600, 60);  // Knob sets patience
  unsigned long now = millis();        // What time is it?

  Serial.print(F("sound "));           // Print the numbers for tuning
  Serial.print(loudness);              // How loud it was
  Serial.print(F("  limit "));         // Label
  Serial.print(limit);                 // Louder than this scares it
  Serial.print(F("  light "));         // Label
  Serial.println(light);               // How bright it is

  if (light < DARK_LEVEL) asleep = true;   // Dark: fall asleep
  if (light > WAKE_LEVEL) asleep = false;  // Bright: wake up

  if (loudness > limit && now > deafUntil) {  // A loud noise?
    hearNoise();                       // React (even when asleep!)
    nextFace = 0;                      // Redraw the face straight away
    return;                            // Start the loop again
  }

  if (annoyance > 0 && now - lastCalm > CALM_TIME) {  // Quiet for a while?
    annoy(-1);                         // Forgive you a little
  }

  if (asleep) {                        // If it is sleeping...
    if (now > nextFace) {              // ...and it is time to redraw
      show(SLEEPING, (now / 600) % 4); // Snore
      nextFace = now + 600;            // Redraw in 0.6 seconds
    }
    return;                            // Skip everything below
  }

  if (now - lastWater > WATER_TIME) {  // Has it been 45 minutes?
    lastWater = now;                   // Restart the water timer
    show(WATER, 0);                    // Show the advice
    playNote(523, 120);                // Ding
    playNote(784, 200);                // Dong
    delay(5000);                       // Time to read it
  }

  if (now > nextNonsense) {            // Time for something random?
    doNonsense();                      // Be weird
    nextNonsense = millis() + random(20000, 45000);  // Again in 20 to 45 s
    nextFace = 0;                      // Go back to the face straight away
  }

  if (now > nextCaption) {             // Time for a new line?
    caption = random(6);               // Pick one of 6
    nextCaption = now + 6000;          // Keep it for 6 seconds
  }

  if (now > nextFace) {                // Time to redraw the face?
    int mood = getMood();              // How does it feel?
    show(mood, (now / 300) % 4);       // Draw that face
    if (mood == ANGRY) nextFace = now + 150;       // Angry: shake quickly
    else if (mood == HAPPY) nextFace = now + 300;  // Happy: float the hearts
    else nextFace = now + random(500, 2000);       // Otherwise: look around
  }
}
