# Grove Beginner Kit Games

Four small games and toys for the **Seeed Grove Beginner Kit**, written as single Arduino sketches with a comment on nearly every line, so beginners can read and change them.

| Game | What it is |
|---|---|
| [Desk Gremlin](desk_gremlin/desk_gremlin.ino) | A moody desk buddy that reacts to touch, noise and light |
| [Fridge Gremlin](fridge_gremlin/fridge_gremlin.ino) | Sleeps in the dark and throws a tantrum when light hits it |
| [Gremlin Stack](gremlin_stack/gremlin_stack.ino) | A falling-block puzzle played with a knob and your shadow |
| [Tilt Racer](tilt_racer/tilt_racer.ino) | Weave through traffic by tilting the board |

The pictures below come from a simulator, not photos of the real screen.

## Getting started

1. Install **U8g2** by oliver in the Arduino IDE's Library Manager.
2. Open a game's `.ino` file. Keep it in the folder with the same name.
3. Choose **Arduino Uno** and your port, then click **Upload**.

## Desk Gremlin

![Desk Gremlin's calm, grumpy, angry and happy faces](images/desk_gremlin.png)

| Do this | What happens |
|---|---|
| Tap the button | Pets it |
| Hold the button | Pokes it, which it hates |
| Clap or shout | Startles it |
| Turn the knob | Changes how easily noise bothers it |
| Turn off the lights | It falls asleep |

The LED shows its mood. Set `BUZZER_ON` to `false` for a silent gremlin.

## Fridge Gremlin

![Fridge Gremlin's angry, sleeping and shocked faces](images/fridge_gremlin.png)

Hide it in a drawer or cupboard with a USB power bank. Light wakes it, the button pokes it, and the knob sets how hard it shakes. A real fridge can get damp, which is bad for the board.

## Gremlin Stack

![Gremlin Stack's title screen and a game in progress](images/gremlin_stack.png)

An original falling-block game with its own set of blocks: Twig, Elbow, Paw, Ears, Cheese, Crumb and Hook. Fill a row to clear it; clearing several at once scores far more. Turn the kit on its side so the screen is tall.

| Control | What it does |
|---|---|
| Knob | Moves the block |
| Button | Rotates it, and starts the game |
| Cover the light sensor | Drops it |

## Tilt Racer

![Two views of the road in Tilt Racer](images/tilt_racer.png)

| Control | What it does |
|---|---|
| Tilt | Steers |
| Knob | Gas |
| Cover the light sensor | Brakes |
| Button | Horn |
| Clap or shout | Nitro |

## If something is off

- **Picture is upside down:** change `FLIP_SCREEN` in the gremlins, or `SCREEN_TURN` in the games.
- **Light or sound reacts wrongly:** adjust the levels at the top of the sketch, such as `DARK_PERCENT` or `CLAP_LEVEL`.
- **Tilt Racer says "No tilt sensor!":** it expects the kit's LIS3DHTR accelerometer at I2C address `0x18` or `0x19`.

## Pins

LED D4, buzzer D5, button D6, knob A0, sound A2, light A6. The OLED and accelerometer use I2C.
