/*
 * MOVE BUTTONS (MENU's tray): where the touch controls' buttons may be
 * dropped, and how the moves are kept. Plain C, so it can be tested off the
 * phone (ios/rig/IOSTouchLayoutTest.c); the overlay (ios/IOSTouch.m) only
 * calls it.
 *
 * A moved button is kept as an offset from the place the layout gives it,
 * so a button never moved keeps its normal place. The offsets are kept per
 * screen size (IOSTouchLayout_Key), as text (IOSTouchLayout_Format).
 */

#ifndef __IOSTOUCHLAYOUT_H__
#define __IOSTOUCHLAYOUT_H__

#ifdef __cplusplus
extern "C" {
#endif

// a round button: its centre and radius (points)
typedef struct {
	float	x, y, r;
} iosTouchCircle_t;

// Where a button may be: the screen, its safe area's insets, and the
// layout's own margins:
// - top to bottom, inside the safe area by margin;
// - across, inside the safe area by margin near the top (the screen's
//   rounded corners, where the top row is), and level with the Dynamic
//   Island (the middle band, island + the button's radius from the middle)
//   inside the safe area; elsewhere as far as edge from the screen's sides
//   (as the FIRE cluster goes)
typedef struct {
	float	w, h;					// the screen (points)
	float	insL, insR, insT, insB;	// its safe area's insets
	float	margin;					// past the safe area (IOSTOUCH_MARGIN)
	float	edge;					// from the screen's side, outside the band (IOSTOUCH_FIRE_EDGE)
	float	island;					// the middle band's half height (IOSTOUCH_ISLAND_BAND)
	float	cornerZone;				// how far down from the top the corners keep to the safe area
} iosTouchArea_t;

// the least gap between two buttons (points)
#define IOSTOUCHLAYOUT_GAP 4.0f
// how far a drop may be moved to find room (points)
#define IOSTOUCHLAYOUT_SEARCH 480.0f
// the longest name a button is kept under
#define IOSTOUCHLAYOUT_NAME 24

// whether a button there is wholly in the area
int		IOSTouchLayout_Fits( const iosTouchCircle_t *c, const iosTouchArea_t *a );

// Where to drop a group of buttons moved together (moving[i] set) by
// (*dx, *dy): the nearest move to it that keeps each of them in the area
// and, with gap >= 0, at least gap from each button not moving (fixed[i] set;
// neither set: left out). The move is changed to that; 1 if one was found
// (0: as near as the area alone allows, or unchanged).
int		IOSTouchLayout_Settle( const iosTouchCircle_t *c, const int *moving, const int *fixed, int n,
							   const iosTouchArea_t *a, float gap, float *dx, float *dy );

// The offsets as text: "NAME:dx,dy;NAME:dx,dy" (only buttons moved; to a
// tenth of a point). Parse sets each named one, zero for the rest; unknown
// names and bad entries are skipped, offsets past the search limit cut.
// Format returns the text's length (0 none moved; -1 out too small).
void	IOSTouchLayout_Parse( const char *text, const char * const *names, int n, float *dx, float *dy );
int		IOSTouchLayout_Format( const char * const *names, int n, const float *dx, const float *dy, char *out, int size );

// the NSUserDefaults key for a screen of w x h points, rounded
// ("iosTouchButtonOffsets" -> "iosTouchButtonOffsets_874x402")
void	IOSTouchLayout_Key( const char *prefix, float w, float h, char *out, int size );

#ifdef __cplusplus
}
#endif

#endif /* !__IOSTOUCHLAYOUT_H__ */
