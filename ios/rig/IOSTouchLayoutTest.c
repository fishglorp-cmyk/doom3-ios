/*
 * Tests for MOVE BUTTONS' plain C part (ios/IOSTouchLayout.c), off the phone:
 *
 *   cc -std=c99 -Wall -Wextra -O2 -I ios ios/IOSTouchLayout.c \
 *      ios/rig/IOSTouchLayoutTest.c -lm -o /tmp/layouttest && /tmp/layouttest
 *
 * (from the repository's top). Prints each check and exits 1 if any fails.
 */

#include "IOSTouchLayout.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures, checks;

#define CHECK(cond, ...) do { \
	checks++; \
	if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

// an iPhone 14 Pro-ish screen in landscape: 852 x 393, insets 59 / 59 / 0 / 21
static iosTouchArea_t Phone(void)
{
	iosTouchArea_t a = { 852.0f, 393.0f, 59.0f, 59.0f, 0.0f, 21.0f, 8.0f, 16.0f, 70.0f, 30.0f };
	return a;
}

static float Dist(const iosTouchCircle_t* a, const iosTouchCircle_t* b, float dx, float dy)
{
	return hypotf(a->x + dx - b->x, a->y + dy - b->y);
}

static void TestFits(void)
{
	iosTouchArea_t a = Phone();
	// FIRE where the layout puts it: 16 from the right edge, near the bottom
	iosTouchCircle_t fire = { 852.0f - 16.0f - 42.0f, 393.0f - 21.0f - 8.0f - 58.0f + 8.0f, 42.0f };
	CHECK(IOSTouchLayout_Fits(&fire, &a), "FIRE's normal place fits");
	// the top row's first button
	iosTouchCircle_t next = { 59.0f + 8.0f + 22.0f, 8.0f + 22.0f, 22.0f };
	CHECK(IOSTouchLayout_Fits(&next, &a), "NEXT WPN's normal place fits");
	// top left corner, past the safe area: no
	iosTouchCircle_t corner = { 16.0f + 22.0f, 8.0f + 22.0f, 22.0f };
	CHECK(!IOSTouchLayout_Fits(&corner, &a), "the top corner is kept clear");
	// level with the Dynamic Island at the edge: no
	iosTouchCircle_t island = { 16.0f + 22.0f, 393.0f * 0.5f, 22.0f };
	CHECK(!IOSTouchLayout_Fits(&island, &a), "the Dynamic Island's band is kept clear");
	// lower left, near the edge, out of the band: yes
	iosTouchCircle_t low = { 16.0f + 22.0f, 393.0f - 21.0f - 8.0f - 22.0f, 22.0f };
	CHECK(IOSTouchLayout_Fits(&low, &a), "low by the edge fits, as the FIRE cluster");
	// over the home indicator: no
	iosTouchCircle_t home = { 426.0f, 393.0f - 20.0f, 22.0f };
	CHECK(!IOSTouchLayout_Fits(&home, &a), "the home indicator is kept clear");
	// off the top: no
	iosTouchCircle_t up = { 426.0f, 10.0f, 22.0f };
	CHECK(!IOSTouchLayout_Fits(&up, &a), "the top margin is kept");
}

static void TestSettleClear(void)
{
	iosTouchArea_t a = Phone();
	// two buttons: dropping the first right onto the second moves it clear
	iosTouchCircle_t c[2] = { { 200.0f, 200.0f, 22.0f }, { 400.0f, 300.0f, 22.0f } };
	int moving[2] = { 1, 0 }, fixed[2] = { 0, 1 };
	float dx = 200.0f, dy = 100.0f;	// straight onto the second
	int ok = IOSTouchLayout_Settle(c, moving, fixed, 2, &a, IOSTOUCHLAYOUT_GAP, &dx, &dy);
	CHECK(ok, "room found next to the other");
	float d = Dist(&c[0], &c[1], dx, dy);
	CHECK(d >= 22.0f + 22.0f + IOSTOUCHLAYOUT_GAP - 0.05f, "at least 4 pt apart (%.2f)", d);
	CHECK(d <= 22.0f + 22.0f + IOSTOUCHLAYOUT_GAP + 2.5f, "and only just moved off (%.2f)", d);
	iosTouchCircle_t m = { c[0].x + dx, c[0].y + dy, c[0].r };
	CHECK(IOSTouchLayout_Fits(&m, &a), "still in the area");

	// a drop already clear stays exactly where it was
	dx = 50.0f; dy = 10.0f;
	ok = IOSTouchLayout_Settle(c, moving, fixed, 2, &a, IOSTOUCHLAYOUT_GAP, &dx, &dy);
	CHECK(ok && dx == 50.0f && dy == 10.0f, "a clear drop isn't moved (%.1f, %.1f)", dx, dy);
}

static void TestSettleArea(void)
{
	iosTouchArea_t a = Phone();
	// dropped off the bottom right: pulled back in, as near as can be
	iosTouchCircle_t c[1] = { { 400.0f, 200.0f, 30.0f } };
	int moving[1] = { 1 }, fixed[1] = { 0 };
	float dx = 600.0f, dy = 300.0f;
	IOSTouchLayout_Settle(c, moving, fixed, 1, &a, IOSTOUCHLAYOUT_GAP, &dx, &dy);
	iosTouchCircle_t m = { c[0].x + dx, c[0].y + dy, c[0].r };
	CHECK(IOSTouchLayout_Fits(&m, &a), "pulled back into the area (%.1f, %.1f)", m.x, m.y);
	CHECK(fabsf(m.x + m.r - (852.0f - 16.0f)) < 2.5f && fabsf(m.y + m.r - (393.0f - 29.0f)) < 2.5f,
		  "into the bottom right corner of it (%.1f, %.1f)", m.x, m.y);

	// a group (FIRE and an arc button) dragged left: all of it kept in
	iosTouchCircle_t g[3] = { { 700.0f, 300.0f, 42.0f }, { 585.0f, 300.0f, 30.0f }, { 100.0f, 100.0f, 22.0f } };
	int gm[3] = { 1, 1, 0 }, gf[3] = { 0, 0, 1 };
	dx = -640.0f; dy = 0.0f;
	IOSTouchLayout_Settle(g, gm, gf, 3, &a, IOSTOUCHLAYOUT_GAP, &dx, &dy);
	iosTouchCircle_t g0 = { g[0].x + dx, g[0].y + dy, g[0].r }, g1 = { g[1].x + dx, g[1].y + dy, g[1].r };
	CHECK(IOSTouchLayout_Fits(&g0, &a) && IOSTouchLayout_Fits(&g1, &a), "the whole group kept in");
	CHECK(fabsf(g1.x - g1.r - 16.0f) < 2.5f, "against the left edge (%.1f)", g1.x - g1.r);
	CHECK(fabsf((g0.x - g1.x) - 115.0f) < 0.01f, "the group keeps its shape");
}

static void TestSettleNoRoom(void)
{
	// a tiny screen with a button filling it: no room clear, but in the area
	iosTouchArea_t a = { 120.0f, 120.0f, 0, 0, 0, 0, 8.0f, 8.0f, 0.0f, 0.0f };
	iosTouchCircle_t c[2] = { { 60.0f, 60.0f, 20.0f }, { 60.0f, 60.0f, 40.0f } };
	int moving[2] = { 1, 0 }, fixed[2] = { 0, 1 };
	float dx = 0.0f, dy = 0.0f;
	int ok = IOSTouchLayout_Settle(c, moving, fixed, 2, &a, IOSTOUCHLAYOUT_GAP, &dx, &dy);
	iosTouchCircle_t m = { c[0].x + dx, c[0].y + dy, c[0].r };
	CHECK(!ok, "no room reported");
	CHECK(IOSTouchLayout_Fits(&m, &a), "but kept in the area");
}

static void TestText(void)
{
	static const char* const names[5] = { "FIRE", "JUMP", "", "NEXTWPN", "SAVE" };
	float dx[5] = { 12.34f, 0.0f, 5.0f, -100.0f, 0.0f }, dy[5] = { -30.0f, 0.0f, 5.0f, 0.04f, 0.0f };
	char text[256];
	int len = IOSTouchLayout_Format(names, 5, dx, dy, text, sizeof(text));
	CHECK(len > 0 && strcmp(text, "FIRE:12.3,-30.0;NEXTWPN:-100.0,0.0") == 0, "formatted: \"%s\"", text);

	float px[5], py[5];
	IOSTouchLayout_Parse(text, names, 5, px, py);
	CHECK(fabsf(px[0] - 12.3f) < 0.001f && fabsf(py[0] + 30.0f) < 0.001f, "FIRE read back");
	CHECK(px[1] == 0.0f && py[1] == 0.0f && px[2] == 0.0f && px[4] == 0.0f, "the others zero");
	CHECK(fabsf(px[3] + 100.0f) < 0.001f && py[3] == 0.0f, "NEXTWPN read back");

	// nothing moved: empty
	float zx[5] = { 0 }, zy[5] = { 0 };
	len = IOSTouchLayout_Format(names, 5, zx, zy, text, sizeof(text));
	CHECK(len == 0 && text[0] == '\0', "nothing moved, no text");

	// too small a buffer
	char tiny[8];
	CHECK(IOSTouchLayout_Format(names, 5, dx, dy, tiny, sizeof(tiny)) == -1 && tiny[0] == '\0', "too small: -1, empty");

	// junk, unknown names, bad numbers, huge values
	IOSTouchLayout_Parse("garbage;FOO:1,2;JUMP:3;SAVE:4,5x;FIRE:1e9,-7;NEXTWPN:nan,2;;:1,1", names, 5, px, py);
	CHECK(px[1] == 0.0f && py[1] == 0.0f, "JUMP without a y skipped");
	CHECK(px[4] == 0.0f && py[4] == 0.0f, "SAVE with junk after skipped");
	CHECK(px[0] == IOSTOUCHLAYOUT_SEARCH && py[0] == -7.0f, "a huge offset cut (%.1f)", px[0]);
	CHECK(px[3] == 0.0f && py[3] == 2.0f, "a NaN read as zero");
	IOSTouchLayout_Parse(NULL, names, 5, px, py);
	CHECK(px[0] == 0.0f && py[3] == 0.0f, "no text: all zero");

	char key[64];
	IOSTouchLayout_Key("iosTouchButtonOffsets", 852.4f, 392.6f, key, sizeof(key));
	CHECK(strcmp(key, "iosTouchButtonOffsets_852x393") == 0, "key \"%s\"", key);
}

int main(void)
{
	TestFits();
	TestSettleClear();
	TestSettleArea();
	TestSettleNoRoom();
	TestText();
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
