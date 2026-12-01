# Third-party notices

## ps5-dualsense-deadzone

[ps5-dualsense-deadzone](https://github.com/Iziman127/ps5-dualsense-deadzone)
by Iziman127 is licensed under the GNU GPL version 3 or later.
The following attribution is based on comparison with upstream revision
[`9492cdb`](https://github.com/Iziman127/ps5-dualsense-deadzone/tree/9492cdbf22acf78357c9f0c97bdcf4f3188e7698).

- `src/ps5_platform.c` contains close matches to process enumeration, paged
  process reads, and memory-map iteration in upstream `src/patch.c`. It also
  uses the same ordered list of reader symbols as upstream `src/functions.h`.
- `src/ps5_deadzone.c` contains close matches to the executable mapping scan in
  upstream `src/patch.c` and matching byte sequences in the stick filter
  assembled from upstream `src/filter-game.S` and `src/filter-home.S`.

DualSense Web adapts these portions for its application structure and circular
filter in games. The affected files carry notices of modification.

## driftcheck5

[driftcheck5](https://github.com/felipemelchior/driftcheck5) by felipemelchior
is a reference for PS5 controller diagnostics and resting-drift measurement.
It is licensed under the GNU GPL version 3 or later.

## PS5 SDL backend and Payload SDK

The PS5 backend of [SDL](https://github.com/ps5-payload-dev/SDL) is a reference
for the controller sample layout. The [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk)
provides the build toolchain and APIs used by the payload.
