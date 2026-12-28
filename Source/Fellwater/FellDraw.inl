// Seconds, sheath mouth above the soles (cm), elevation, yaw, roll,
// withdrawal from the seat (cm), and torso turn. Read by scabbard.py too.
constexpr FDrawKey SheathTrack[] = {
	{ 0.00,  -4, -27,  98, -42, -177, 82,   0,   0 },
	{ 0.15,  -4, -27,  98, -42, -177, 82,   0, -10 },
	{ 0.30,   0, -33,  97, -39, -167, 84,   0, -26 },
	{ 0.36,   0, -35,  96, -35, -164, 86,   2, -27 },
	// Push the throat out past the left hip and flatten the draw at the
	// waist. The hand can cross without coming up into the player's eyes.
	{ 0.47,  -9, -39,  94, -28, -157, 86,  21, -23 },
	{ 0.66, -23, -45,  94, -16, -151, 84,  59, -24 },
	{ 0.84, -41, -54,  94, -14, -148, 82,  96, -32 },
	{ 0.93, -49, -54,  96, -14, -148, 82, 106, -35 },
	{ 1.03, -47, -52,  95, -17, -152, 82, 106, -30 },
	{ 1.16, -28, -42,  94, -32, -164, 81, 106, -14 },
	{ 1.30,  -8, -34,  97, -44, -170, 80, 106,  -4 },
	{ 1.41,  -3, -28,  98, -41, -176, 82, 106,   3 },
	{ 1.48,  -4, -27,  98, -42, -177, 82, 106,   2 },
};

// After the tip clears the mouth, turn the edge out and around the left arm.
// Positions now refer to the hilt centre in the same frame.
constexpr FDrawKey ClearTrack[] = {
	{ 0.93, 53.69,10.17, 126.19, -14, -148, 82, 0, -35 },
	{ 1.00, 54,    13,   129,    -14, -137, 79, 0, -32 },
	{ 1.09, 47,    14,   131,    -26, -101, 65, 0, -23 },
	{ 1.18, 36,    14,   125,    -36,  -61, 54, 0, -12 },
	{ 1.28, 32,    16,   126,    -14,  -24, 70, 0,  -5 },
	{ 1.39, 39,    17,   136,     25,   -2, 81, 0,   2 },
	{ 1.48, 43,    17,   139,     39,    4, 83, 0,   2 },
};
