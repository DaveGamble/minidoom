// Based on the linedef type table in The Unofficial Doom Specs v1.666 (1994) by Matt Fell, section 4-3-2. Thank you, Matt!
//
// One row for every type in that table, with all of its columns except the version marker, whether we use them yet or not. The comments are ours.
// { type, class, activation, sound, speed, rest, change, destination, offset, flags }
//
// activation: how you set it off. W crossing it, S pressing it, G shooting it. 1 works a single time, R as often as you like. n needs no tag, m means monsters count too, & means nothing else can move that sector again.
// rest: seconds before it goes back. -1 stays there.
// change: what the floor turns into. All of them swap the texture. TX also makes the sector type 0, and TXP and NXP can hand over a secret or damaging type instead. T copies whatever is on the right of the line you set off, N copies a neighbour (across the earliest two-sided line in the map).
//
// What the columns don't tell you:
// - S lines have to be pressed from their right, and teleporters have to be entered from there.
// - If a floor told to go down is already too low, or one told to go up is already too high, it jumps instead of gliding.
// - mDoor: moves whatever sector is behind the line.
// - Here: takes no notice of the ceiling, so it can end up inside it.
// - Repeats: goes back and forth until something Stops it, and only another start can wake it up again, with the limits it had before. Moving floors swing between LIF and HIF. Crushers swing between where the ceiling began and 8 above the floor.
// - Donut: hole, ring, outside. The ring comes up to the outside's height and takes its texture and type. The hole comes down to the same height.
// - Steps: follow the earliest line facing out of each step to find the next, adding offset each time. Give up if the floor looks different, it's been used, or it's not allowed to move.
// - Teleporters: if there's a choice of destination, the earliest sector with a landing spot wins.
// - 35: the table has a light level of 0 here, but the game may use 35. Check before relying on it.
// - Types 78 and 85 are missing because they don't do anything.
{   1, mDoor, "nSRm", door,   med,     4, same,  LEC,      -4, 0 },	// Door opens, waits, then shuts.
{   2, rDoor, "W1",   door,   med,    -1, same,  LEC,      -4, 0 },	// Door opens for good.
{   3, rDoor, "W1",   door,   med,    -1, same,  OwnF,      0, 0 },	// Door shuts for good.
{   4, rDoor, "W1",   door,   med,     4, same,  LEC,      -4, 0 },	// Door opens, waits, then shuts.
{   5, Floor, "W1",   mover,  slow,   -1, same,  LIC,       0, 0 },	// Floor goes up to the lowest ceiling around.
{   6, Crush, "W1&",  crush,  med,     0, same,  OwnF,      8, Repeats | Crushes | FastHurt },	// Crusher starts, quick damage.
{   7, Stair, "S1",   mover,  slow,   -1, same,  Steps,     8, 0 },	// Builds a staircase, 8 per step.
{   8, Stair, "W1",   mover,  slow,   -1, same,  Steps,     8, 0 },	// Builds a staircase, 8 per step.
{   9, Floor, "S1",   mover,  slow,   -1, NXP,   Donut,     0, 0 },	// Pillar sinks while the pool around it fills in.
{  10, Lift,  "W1",   lift,   fast,    3, same,  LIF,       0, 0 },	// Lift: sinks, waits, returns.
{  11, Exit,  "nS-",  clunk,  still,  -1, same,  Next,      0, 0 },	// Leaves for the following map.
{  12, Light, "W1",   quiet,  still,  -1, same,  HE,        0, 0 },	// Lights brighten to match the brightest neighbour.
{  13, Light, "W1",   quiet,  still,  -1, same,  Value,   255, 0 },	// Lights go to full.
{  14, Floor, "S1&",  mover,  slow,   -1, TX,    Here,     32, 0 },	// Floor goes up by 32.
{  15, Floor, "S1&",  mover,  slow,   -1, TX,    Here,     24, 0 },	// Floor goes up by 24.
{  16, rDoor, "W1",   door,   med,    30, same,  OwnF,      0, 0 },	// Door shuts for 30 seconds.
{  17, Light, "W1",   quiet,  still,  -1, same,  Blink,     0, 0 },	// Lights start flashing.
{  18, Floor, "S1",   mover,  slow,   -1, same,  nhEF,      0, 0 },	// Floor goes up to meet the next one above it.
{  19, Floor, "W1",   mover,  slow,   -1, same,  HEF,       0, 0 },	// Floor goes down to its highest neighbour.
{  20, Floor, "S1&",  mover,  slow,   -1, TX,    nhEF,      0, 0 },	// Floor goes up to meet the next one above it.
{  21, Lift,  "S1",   lift,   fast,    3, same,  LIF,       0, 0 },	// Lift: sinks, waits, returns.
{  22, Floor, "W1&",  mover,  slow,   -1, TX,    nhEF,      0, 0 },	// Floor goes up to meet the next one above it.
{  23, Floor, "S1",   mover,  slow,   -1, same,  LEF,       0, 0 },	// Floor goes down to its lowest neighbour.
{  24, Floor, "G1",   mover,  slow,   -1, same,  LIC,       0, 0 },	// Floor goes up to the lowest ceiling around.
{  25, Crush, "W1&",  crush,  med,     0, same,  OwnF,      8, Repeats | Crushes | SlowHurt },	// Crusher starts, lingering damage.
{  26, mDoor, "nSR",  door,   med,     4, same,  LEC,      -4, BlueKey },	// Door opens, waits, then shuts (blue key).
{  27, mDoor, "nSR",  door,   med,     4, same,  LEC,      -4, YellowKey },	// Door opens, waits, then shuts (yellow key).
{  28, mDoor, "nSR",  door,   med,     4, same,  LEC,      -4, RedKey },	// Door opens, waits, then shuts (red key).
{  29, rDoor, "S1",   door,   med,     4, same,  LEC,      -4, 0 },	// Door opens, waits, then shuts.
{  30, Floor, "W1",   mover,  slow,   -1, same,  SLT,       0, 0 },	// Floor goes up by the height of its smallest lower texture.
{  31, mDoor, "nS1",  door,   med,    -1, same,  LEC,      -4, 0 },	// Door opens for good.
{  32, mDoor, "nS1",  door,   med,    -1, same,  LEC,      -4, BlueKey },	// Door opens for good (blue key).
{  33, mDoor, "nS1",  door,   med,    -1, same,  LEC,      -4, RedKey },	// Door opens for good (red key).
{  34, mDoor, "nS1",  door,   med,    -1, same,  LEC,      -4, YellowKey },	// Door opens for good (yellow key).
{  35, Light, "W1",   quiet,  still,  -1, same,  Value,     0, 0 },	// Lights go out.
{  36, Floor, "W1",   mover,  fast,   -1, same,  HEF,       8, 0 },	// Floor rushes down to its highest neighbour, but stops 8 short.
{  37, Floor, "W1",   mover,  slow,   -1, NXP,   LEF,       0, 0 },	// Floor goes down to its lowest neighbour.
{  38, Floor, "W1",   mover,  slow,   -1, same,  LEF,       0, 0 },	// Floor goes down to its lowest neighbour.
{  39, Telpt, "W1m",  tport,  still,  -1, same,  Tport,     0, 0 },	// Teleporter.
{  40, Ceil,  "W1",   mover,  slow,   -1, same,  HEC,       0, 0 },	// Ceiling rises to match its tallest neighbour.
{  41, Ceil,  "S1",   mover,  slow,   -1, same,  OwnF,      0, 0 },	// Ceiling comes all the way down.
{  42, rDoor, "SR",   door,   med,    -1, same,  OwnF,      0, 0 },	// Door shuts for good.
{  43, Ceil,  "SR",   mover,  slow,   -1, same,  OwnF,      0, 0 },	// Ceiling comes all the way down.
{  44, Ceil,  "W1",   mover,  slow,   -1, same,  OwnF,      8, 0 },	// Ceiling comes down, leaving a gap of 8.
{  45, Floor, "SR",   mover,  slow,   -1, same,  HEF,       0, 0 },	// Floor goes down to its highest neighbour.
{  46, mDoor, "nGR",  door,   med,    -1, same,  LEC,      -4, 0 },	// Door opens for good.
{  47, Floor, "G1&",  mover,  slow,   -1, TX,    nhEF,      0, 0 },	// Floor goes up to meet the next one above it.
{  48, Spec,  "n--",  quiet,  still,  -1, same,  Scroll,    0, 0 },	// Texture slides along the wall.
{  49, Ceil,  "S1",   mover,  slow,   -1, same,  OwnF,      8, 0 },	// Ceiling comes down, leaving a gap of 8.
{  50, rDoor, "S1",   door,   med,    -1, same,  OwnF,      0, 0 },	// Door shuts for good.
{  51, Exit,  "nS-",  clunk,  still,  -1, same,  Secret,    0, 0 },	// Leaves for the secret map.
{  52, Exit,  "nW-",  clunk,  still,  -1, same,  Next,      0, 0 },	// Leaves for the following map.
{  53, MvFlr, "W1&",  lift,   slow,    3, same,  LIF,       0, Repeats },	// Floor starts bobbing between its neighbours.
{  54, MvFlr, "W1&",  quiet,  still,  -1, same,  Stop,      0, 0 },	// Floor stops bobbing.
{  55, Floor, "S1",   mover,  slow,   -1, same,  LIC,      -8, Crushes },	// Floor goes up to the lowest ceiling around, but stops 8 short, and squashes.
{  56, Floor, "W1&",  mover,  slow,   -1, same,  LIC,      -8, Crushes },	// Floor goes up to the lowest ceiling around, but stops 8 short, and squashes.
{  57, Crush, "W1&",  quiet,  still,  -1, same,  Stop,      0, 0 },	// Crusher stops.
{  58, Floor, "W1",   mover,  slow,   -1, same,  Here,     24, 0 },	// Floor goes up by 24.
{  59, Floor, "W1&",  mover,  slow,   -1, TXP,   Here,     24, 0 },	// Floor goes up by 24.
{  60, Floor, "SR",   mover,  slow,   -1, same,  LEF,       0, 0 },	// Floor goes down to its lowest neighbour.
{  61, rDoor, "SR",   door,   med,    -1, same,  LEC,      -4, 0 },	// Door opens for good.
{  62, Lift,  "SR",   lift,   fast,    3, same,  LIF,       0, 0 },	// Lift: sinks, waits, returns.
{  63, rDoor, "SR",   door,   med,     4, same,  LEC,      -4, 0 },	// Door opens, waits, then shuts.
{  64, Floor, "SR",   mover,  slow,   -1, same,  LIC,       0, 0 },	// Floor goes up to the lowest ceiling around.
{  65, Floor, "SR",   mover,  slow,   -1, same,  LIC,      -8, Crushes },	// Floor goes up to the lowest ceiling around, but stops 8 short, and squashes.
{  66, Floor, "SR&",  mover,  slow,   -1, TX,    Here,     24, 0 },	// Floor goes up by 24.
{  67, Floor, "SR&",  mover,  slow,   -1, TX,    Here,     32, 0 },	// Floor goes up by 32.
{  68, Floor, "SR&",  mover,  slow,   -1, TX,    nhEF,      0, 0 },	// Floor goes up to meet the next one above it.
{  69, Floor, "SR",   mover,  slow,   -1, same,  nhEF,      0, 0 },	// Floor goes up to meet the next one above it.
{  70, Floor, "SR",   mover,  fast,   -1, same,  HEF,       8, 0 },	// Floor rushes down to its highest neighbour, but stops 8 short.
{  71, Floor, "S1",   mover,  fast,   -1, same,  HEF,       8, 0 },	// Floor rushes down to its highest neighbour, but stops 8 short.
{  72, Ceil,  "WR",   mover,  slow,   -1, same,  OwnF,      8, 0 },	// Ceiling comes down, leaving a gap of 8.
{  73, Crush, "WR&",  crush,  slow,    0, same,  OwnF,      8, Repeats | Crushes | SlowHurt },	// Crusher starts, lingering damage.
{  74, Crush, "WR&",  quiet,  still,  -1, same,  Stop,      0, 0 },	// Crusher stops.
{  75, rDoor, "WR",   door,   med,    -1, same,  OwnF,      0, 0 },	// Door shuts for good.
{  76, rDoor, "WR",   door,   med,    30, same,  OwnF,      0, 0 },	// Door shuts for 30 seconds.
{  77, Crush, "WR&",  crush,  med,     0, same,  OwnF,      8, Repeats | Crushes | FastHurt },	// Crusher starts, quick damage.
{  79, Light, "WR",   quiet,  still,  -1, same,  Value,     0, 0 },	// Lights go out.
{  80, Light, "WR",   quiet,  still,  -1, same,  HE,        0, 0 },	// Lights brighten to match the brightest neighbour.
{  81, Light, "WR",   quiet,  still,  -1, same,  Value,   255, 0 },	// Lights go to full.
{  82, Floor, "WR",   mover,  slow,   -1, same,  LEF,       0, 0 },	// Floor goes down to its lowest neighbour.
{  83, Floor, "WR",   mover,  slow,   -1, same,  HEF,       0, 0 },	// Floor goes down to its highest neighbour.
{  84, Floor, "WR",   mover,  slow,   -1, NXP,   LEF,       0, 0 },	// Floor goes down to its lowest neighbour.
{  86, rDoor, "WR",   door,   med,    -1, same,  LEC,      -4, 0 },	// Door opens for good.
{  87, MvFlr, "WR&",  lift,   slow,    3, same,  LIF,       0, Repeats },	// Floor starts bobbing between its neighbours.
{  88, Lift,  "WRm",  lift,   fast,    3, same,  LIF,       0, 0 },	// Lift: sinks, waits, returns.
{  89, MvFlr, "WR&",  quiet,  still,  -1, same,  Stop,      0, 0 },	// Floor stops bobbing.
{  90, rDoor, "WR",   door,   med,     4, same,  LEC,      -4, 0 },	// Door opens, waits, then shuts.
{  91, Floor, "WR",   mover,  slow,   -1, same,  LIC,       0, 0 },	// Floor goes up to the lowest ceiling around.
{  92, Floor, "WR",   mover,  slow,   -1, same,  Here,     24, 0 },	// Floor goes up by 24.
{  93, Floor, "WR&",  mover,  slow,   -1, TXP,   Here,     24, 0 },	// Floor goes up by 24.
{  94, Floor, "WR&",  mover,  slow,   -1, same,  LIC,      -8, Crushes },	// Floor goes up to the lowest ceiling around, but stops 8 short, and squashes.
{  95, Floor, "WR&",  mover,  slow,   -1, TX,    nhEF,      0, 0 },	// Floor goes up to meet the next one above it.
{  96, Floor, "WR",   mover,  slow,   -1, same,  SLT,       0, 0 },	// Floor goes up by the height of its smallest lower texture.
{  97, Telpt, "WRm",  tport,  still,  -1, same,  Tport,     0, 0 },	// Teleporter.
{  98, Floor, "WR",   mover,  fast,   -1, same,  HEF,       8, 0 },	// Floor rushes down to its highest neighbour, but stops 8 short.
{  99, rDoor, "SR",   blaze,  turbo,  -1, same,  LEC,      -4, BlueKey },	// Fast door opens for good (blue key).
{ 100, Stair, "W1",   mover,  turbo,  -1, same,  Steps,    16, Crushes },	// Builds a staircase, 16 per step, and squashes.
{ 101, Floor, "S1",   mover,  slow,   -1, same,  LIC,       0, 0 },	// Floor goes up to the lowest ceiling around.
{ 102, Floor, "S1",   mover,  slow,   -1, same,  HEF,       0, 0 },	// Floor goes down to its highest neighbour.
{ 103, rDoor, "S1",   door,   med,    -1, same,  LEC,      -4, 0 },	// Door opens for good.
{ 104, Light, "W1",   quiet,  still,  -1, same,  LE,        0, 0 },	// Lights dim to match the darkest neighbour.
{ 105, rDoor, "S1",   blaze,  turbo,   4, same,  LEC,      -4, 0 },	// Fast door opens, waits, then shuts.
{ 106, rDoor, "WR",   blaze,  turbo,  -1, same,  LEC,      -4, 0 },	// Fast door opens for good.
{ 107, rDoor, "WR",   blaze,  turbo,  -1, same,  OwnF,      0, 0 },	// Fast door shuts for good.
{ 108, rDoor, "W1",   blaze,  turbo,   4, same,  LEC,      -4, 0 },	// Fast door opens, waits, then shuts.
{ 109, rDoor, "W1",   blaze,  turbo,  -1, same,  LEC,      -4, 0 },	// Fast door opens for good.
{ 110, rDoor, "W1",   blaze,  turbo,  -1, same,  OwnF,      0, 0 },	// Fast door shuts for good.
{ 111, rDoor, "WR",   blaze,  turbo,   4, same,  LEC,      -4, 0 },	// Fast door opens, waits, then shuts.
{ 112, rDoor, "S1",   blaze,  turbo,  -1, same,  LEC,      -4, 0 },	// Fast door opens for good.
{ 113, rDoor, "S1",   blaze,  turbo,  -1, same,  OwnF,      0, 0 },	// Fast door shuts for good.
{ 114, rDoor, "SR",   blaze,  turbo,   4, same,  LEC,      -4, 0 },	// Fast door opens, waits, then shuts.
{ 115, rDoor, "SR",   blaze,  turbo,  -1, same,  LEC,      -4, 0 },	// Fast door opens for good.
{ 116, rDoor, "SR",   blaze,  turbo,  -1, same,  OwnF,      0, 0 },	// Fast door shuts for good.
{ 117, mDoor, "nSR",  blaze,  turbo,   4, same,  LEC,      -4, 0 },	// Fast door opens, waits, then shuts.
{ 118, mDoor, "nS1",  blaze,  turbo,  -1, same,  LEC,      -4, 0 },	// Fast door opens for good.
{ 119, Floor, "W1",   mover,  slow,   -1, same,  nhEF,      0, 0 },	// Floor goes up to meet the next one above it.
{ 120, Lift,  "WR",   lift,   turbo,   3, same,  LIF,       0, 0 },	// Fast lift: sinks, waits, returns.
{ 121, Lift,  "W1",   lift,   turbo,   3, same,  LIF,       0, 0 },	// Fast lift: sinks, waits, returns.
{ 122, Lift,  "S1",   lift,   turbo,   3, same,  LIF,       0, 0 },	// Fast lift: sinks, waits, returns.
{ 123, Lift,  "SR",   lift,   turbo,   3, same,  LIF,       0, 0 },	// Fast lift: sinks, waits, returns.
{ 124, Exit,  "nW-",  clunk,  still,  -1, same,  Secret,    0, 0 },	// Leaves for the secret map.
{ 125, Telpt, "W1m",  tport,  still,  -1, same,  Tport,     0, MonstersOnly },	// Teleporter that ignores the player.
{ 126, Telpt, "WRm",  tport,  still,  -1, same,  Tport,     0, MonstersOnly },	// Teleporter that ignores the player.
{ 127, Stair, "S1",   mover,  turbo,  -1, same,  Steps,    16, Crushes },	// Builds a staircase, 16 per step, and squashes.
{ 128, Floor, "WR",   mover,  slow,   -1, same,  nhEF,      0, 0 },	// Floor goes up to meet the next one above it.
{ 129, Floor, "WR",   mover,  turbo,  -1, same,  nhEF,      0, 0 },	// Floor rushes up to meet the next one above it.
{ 130, Floor, "W1",   mover,  turbo,  -1, same,  nhEF,      0, 0 },	// Floor rushes up to meet the next one above it.
{ 131, Floor, "S1",   mover,  turbo,  -1, same,  nhEF,      0, 0 },	// Floor rushes up to meet the next one above it.
{ 132, Floor, "SR",   mover,  turbo,  -1, same,  nhEF,      0, 0 },	// Floor rushes up to meet the next one above it.
{ 133, rDoor, "S1",   blaze,  turbo,  -1, same,  LEC,      -4, BlueKey },	// Fast door opens for good (blue key).
{ 134, rDoor, "SR",   blaze,  turbo,  -1, same,  LEC,      -4, RedKey },	// Fast door opens for good (red key).
{ 135, rDoor, "S1",   blaze,  turbo,  -1, same,  LEC,      -4, RedKey },	// Fast door opens for good (red key).
{ 136, rDoor, "SR",   blaze,  turbo,  -1, same,  LEC,      -4, YellowKey },	// Fast door opens for good (yellow key).
{ 137, rDoor, "S1",   blaze,  turbo,  -1, same,  LEC,      -4, YellowKey },	// Fast door opens for good (yellow key).
{ 138, Light, "SR",   clunk,  still,  -1, same,  Value,   255, 0 },	// Lights go to full.
{ 139, Light, "SR",   clunk,  still,  -1, same,  Value,     0, 0 },	// Lights go out.
{ 140, Floor, "S1",   mover,  med,    -1, same,  Here,    512, 0 },	// Floor goes up by 512.
{ 141, Crush, "W1&",  silent, slow,    0, same,  OwnF,      8, Repeats | Crushes | SlowHurt }	// Crusher starts, lingering damage, no noise.
