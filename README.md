# Hexapod  

This is my personal project to build a Hexapod robot, based on a set of Pico W2 microontrollers.

Each leg has three joints, so that's 18 GPIO pins just for the servos.
Two pins for the UART for calibration and debugging
I'll have a second controller for directing the legs, based on input from an RC receiver.

Schematics and PBC layouts for the various boards are developed with Kicad.

See [docs/components.md](docs/components.md) for what to check when buying parts for the board.
