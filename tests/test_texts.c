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
    static const char *const functions[] = {"forward", "back", "left", "right", "jump", "brake", "map", "click", "camera"};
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
    expect(0, "TestTutorial_Header", "W: go", NULL);
    expect(0, "Quest", "W: go", NULL);
    expect(1, "TestTutorial", "Halte die rechte Maustaste", "Halte <camera>");
    expect(1, "TestTutorial", "Leertaste: hopp", "<jump> hopp");
    expect(2, "TestTutorial", "om du vänsterklickar på den", "om du klickar <click> på den");
    expect(3, "TestTutorial", "Hvis du venstreklikker på det", "Hvis du klikker <click> på det");
    expect(4, "TestTutorial", "paina M-näppäintä", "paina <map>");
    expect(5, "TestTutorial", "stiskni levé tlačítko myši", "stiskni <click>");
    expect(6, "TestTutorial", "a bal egérgombbal", "a <click> gombbal");
    texts_replace(0, "TestTutorial", "W: a long way to go", little, sizeof little);
    if (strlen(little) >= sizeof little)
        failures++;
    printf("%d failures\n", failures);
    return failures != 0;
}
