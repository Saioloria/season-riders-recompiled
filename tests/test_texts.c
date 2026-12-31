#include <stdio.h>
#include <string.h>

#include "engine_info.h"
#include "font_pictures.h"
#include "native32.h"
#include "texts.h"

const engine_info_t engine_info = {0};
const recomp_dispatch_entry_t recomp_dispatch_table[] = {{0}};
const uint32_t recomp_dispatch_count = 0;

static int failures;

static void add_symbols(const char *text, char *result)
{
    static const char *const functions[] = {"forward", "back", "left", "right", "jump", "brake", "map", "click", "camera", "faster", "slower"};
    while (*text) {
        size_t taken = 0;
        for (size_t i = 0; i < sizeof functions / sizeof functions[0] && *text == '<'; i++) {
            size_t length = strlen(functions[i]);
            if (strncmp(text + 1, functions[i], length) || text[length + 1] != '>')
                continue;
            strcpy(result, font_pictures_symbol(functions[i]));
            taken = length + 2;
        }
        if (!taken)
            *result = *text, result[1] = 0;
        text += taken ? taken : 1;
        result += strlen(result);
    }
    *result = 0;
}

static void expect(int language, const char *key, const char *text, const char *wanted)
{
    char result[512], right[512];
    add_symbols(wanted ? wanted : text, right);
    bool changed = texts_replace(language, key, text, result, sizeof result);
    if (changed == (wanted != NULL) && (!changed || !strcmp(result, right)))
        return;
    printf("wrong: %s\n  became %s\n", text, result);
    failures++;
}

int main(void)
{
    char little[8];
    expect(0, "TestTutorial", "W: go\nS: back\nWait: here", "<forward> go\n<back> back\nWait: here");
    expect(0, "TestTutorial", "Click on the left mouse button to go", "Press <click> to go");
    expect(0, "TestTutorial", "Do it by pressing Space.", "Do it by pressing <jump>.");
    expect(0, "TestTutorial", "Nothing to do here", NULL);
    expect(1, "TestTutorial", "Du gehst so: W: Los. S: Halt. Leertaste: Hopp", "Du gehst so:\n<forward> Los.\n<back> Halt.\n<jump> Hopp");
    expect(1, "TestRidingTutorial", "So reitest du: W: Los. X: Halt", "So reitest du:\n<faster> Los.\n<brake> Halt");
    expect(1, "TestTutorial", "Zwei Wege: B: Dorf. Plan A. Wiese", NULL);
    expect(0, "TestTutorial_Header", "W: go", NULL);
    expect(0, "Quest", "W: go", NULL);
    expect(1, "TestTutorial", "Halte die rechte Maustaste", "Halte <camera>");
    expect(1, "TestTutorial", "Leertaste: hopp", "<jump> hopp");
    expect(2, "TestTutorial", "om du vänsterklickar på den", "om du klickar <click> på den");
    expect(3, "TestTutorial", "Hvis du venstreklikker på det", "Hvis du klikker <click> på det");
    expect(4, "TestTutorial", "paina M-näppäintä", "paina <map>");
    expect(5, "TestTutorial", "stiskni levé tlačítko myši", "stiskni <click>");
    expect(6, "TestTutorial", "a bal egérgombbal", "a <click> gombbal");
    expect(0, "TestTutorial", "Hop with the Space bar.", "Hop with <jump>.");
    expect(1, "TestTutorial", "mit die Taste „M“ und die Taste M", "mit <map> und <map>");
    expect(3, "TestTutorial", "Hopp: mellomromstasten (Space)", "Hopp: <jump>");
    expect(4, "TestTutorial", "Pidä vasen hiiripainike alas painettuna ja vedä se. Vapauta hiiripainike", "Vedä se. Paina <click>");
    expect(5, "TestTutorial", "klikni levým tlačítkem myši", "klikni <click>");
    expect(0, "TestRidingTutorial", "W: go\nS: slow\nX: stop", "<faster> go\n<slower> slow\n<brake> stop");
    expect(0, "TestTutorial", "You go with the keyboard.\nW: go", "You go like this:\n<forward> go");
    expect(1, "TestTutorial", "Wenn du links klickst, geht es weiter", "Wenn du <click> drückst, geht es weiter");
    expect(0, "TestTutorial", "Space: hop", "<jump> hop");
    expect(0, "TestTutorial", "Then move the cursor to it, click again and wait", "Then move it to it, press <click> again and wait");
    expect(1, "TestTutorial", "Bewege den Cursor zum Baum, klicke erneut", "Bewege es zum Baum, drücke erneut <click>");
    expect(2, "TestTutorial", "Din muspekare blir en borste om du", "Du tar en borste i handen om du");
    expect(3, "TestTutorial", "for å gjøre den om til en markør.", "for å ta den i hånden.");
    expect(4, "TestTutorial", "ja siirrä kursori tallissa olevaan", "ja vie se tallissa olevaan");
    expect(5, "TestTutorial", "znovu klikni, a tím", "znovu stiskni <click>, a tím");
    expect(6, "TestTutorial", "Most mozgasd a kurzort oda", "Most vidd oda");
    texts_replace(0, "TestTutorial", "W: a long way to go", little, sizeof little);
    if (strlen(little) >= sizeof little)
        failures++;
    printf("%d failures\n", failures);
    return failures != 0;
}
