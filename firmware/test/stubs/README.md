Minimal stand-ins for the Pico SDK headers the firmware includes, so the
hardware-independent logic can be compiled and exercised with a host compiler.

They declare only what the firmware actually uses. They are not a Pico
emulator, and nothing here is compiled into the real build.
