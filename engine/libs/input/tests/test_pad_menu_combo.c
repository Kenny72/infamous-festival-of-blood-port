/* The controller shortcut that opens the F2 menu (pad_menu_combo.h): the setting's text, what counts at start, and
 * what the game sees while the buttons are held.
 *   clang -std=gnu17 -Wall -Wextra libs/input/tests/test_pad_menu_combo.c -o test_pad_menu_combo && ./test_pad_menu_combo
 */
#include "../pad_menu_combo.h"
#include <stdlib.h>
static int fails;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
#define B(n) ((uint32_t)1 << (n))
int main(void)
{
    uint32_t m = 99;
    char t[48];
    CHECK(pmc_parse("l3+r3", &m) && m == PMC_DEFAULT);
    CHECK(pmc_parse(" L3 + R3 ", &m) && m == PMC_DEFAULT);
    CHECK(pmc_parse("back+start", &m) && m == (B(4) | B(6)));
    CHECK(pmc_parse("lt+rt+a", &m) && m == (B(21) | B(22) | B(0)));
    CHECK(pmc_parse("off", &m) && m == 0);
    CHECK(pmc_parse("Touchpad", &m) && m == B(20));
    m = 77;
    CHECK(!pmc_parse(NULL, &m) && !pmc_parse("", &m) && !pmc_parse("l3+", &m) && !pmc_parse("+l3", &m) && !pmc_parse("l3+off", &m));
    CHECK(!pmc_parse("ps", &m) && !pmc_parse("ls_up+l3", &m) && !pmc_parse("l1+r1+l3+r3", &m) && !pmc_parse("nonsense", &m));
    CHECK(!pmc_parse("averyveryverylongnamethatisnotabutton", &m) && m == 77);
    /* every one, two and three buttons: written and read back the same, and short enough for the settings file */
    int n = 0;
    for (uint32_t a = 0; a < 23; a++) for (uint32_t b = a; b < 23; b++) for (uint32_t c = b; c < 23; c++) {
        const uint32_t want = B(a) | B(b) | B(c);
        if (want & ~PMC_MASK) continue;
        pmc_format(want, t, sizeof t);
        CHECK(pmc_parse(t, &m) && m == want);
        n++;
    }
    pmc_format(0, t, sizeof t); CHECK(!strcmp(t, "off"));
    /* at start */
    CHECK(pmc_at_start(NULL, NULL) == PMC_DEFAULT && pmc_at_start("", "1") == PMC_DEFAULT && pmc_at_start("rubbish", NULL) == PMC_DEFAULT);
    CHECK(pmc_at_start(NULL, "0") == 0 && pmc_at_start("share+options", "0") == (B(4) | B(6)) && pmc_at_start("off", NULL) == 0);
    /* the game: a part of it passes, all of it does not, and neither does the last one let go */
    uint32_t h = 0;
    const uint32_t k = B(9) | B(10);
    CHECK(pmc_hide(B(9), k, &h) == B(9));
    CHECK(pmc_hide(k | B(0), k, &h) == B(0));
    CHECK(pmc_hide(B(10) | B(0), k, &h) == B(0));
    CHECK(pmc_hide(0, k, &h) == 0 && h == 0);
    CHECK(pmc_hide(B(10), k, &h) == B(10));
    CHECK(pmc_hide(0xFFFF, 0, &h) == 0xFFFF);            /* off: nothing is hidden */
    CHECK(pmc_hide(k, k, &h) == 0 && pmc_hide(B(9), B(4) | B(6), &h) == 0 && pmc_hide(0, B(4) | B(6), &h) == 0 && pmc_hide(B(9), B(4) | B(6), &h) == B(9));   /* changed while held */
    printf("%s (%d shortcuts written and read)\n", fails ? "FAILED" : "test_pad_menu_combo: ok", n);
    return fails != 0;
}
