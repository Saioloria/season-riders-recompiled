#include "words.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "log.h"

#define LANGUAGES 7
#define TEXTS "Data\\Word.pxw"
#define HEADER 16
#define ENTRY 8

static const char *const names[LANGUAGES] = {"Options", "Optionen", "Alternativ", "Valg", "Valinnat", "Nastaven\xc3\xad", "Be\xc3\xa1ll\xc3\xadt\xc3\xa1sok"};
static const char *const words[WORDS][LANGUAGES] = {
    {"Controls", "Steuerung", "Kontroller", "Kontroller", "Ohjaus", "Ovl\xc3\xa1""d\xc3\xa1n\xc3\xad", "Ir\xc3\xa1ny\xc3\xadt\xc3\xa1s"},
    {"modern", "modern", "modern", "moderne", "moderni", "modern\xc3\xad", "modern"},
    {"original", "original", "original", "original", "alkuper\xc3\xa4inen", "p\xc5\xafvodn\xc3\xad", "eredeti"},
    {"Camera speed", "Kameratempo", "Kamerahastighet", "Kamerahastighet", "Kameran nopeus", "Rychlost kamery", "Kamera sebess\xc3\xa9ge"},
    {"Invert camera", "Kamera umkehren", "Invertera kamera", "Inverter kamera", "K\xc3\xa4\xc3\xa4nn\xc3\xa4 kamera", "Obr\xc3\xa1tit kameru", "Ford\xc3\xadtott kamera"},
    {"Swap sticks", "Sticks tauschen", "Byt spakar", "Bytt stikker", "Vaihda tatit", "Prohodit p\xc3\xa1\xc4\x8dky", "Karok cser\xc3\xa9je"},
    {"Vibration", "Vibration", "Vibration", "Vibrasjon", "V\xc3\xa4rin\xc3\xa4", "Vibrace", "Rezg\xc3\xa9s"},
    {"on", "an", "p\xc3\xa5", "p\xc3\xa5", "p\xc3\xa4\xc3\xa4ll\xc3\xa4", "zapnuto", "be"},
    {"off", "aus", "av", "av", "pois", "vypnuto", "ki"},
    {"Fullscreen", "Vollbild", "Helsk\xc3\xa4rm", "Fullskjerm", "Koko n\xc3\xa4ytt\xc3\xb6", "Cel\xc3\xa1 obrazovka", "Teljes k\xc3\xa9perny\xc5\x91"},
    {"Keyboard", "Tastatur", "Tangentbord", "Tastatur", "N\xc3\xa4pp\xc3\xa4imist\xc3\xb6", "Kl\xc3\xa1vesnice", "Billenty\xc5\xb1zet"},
    {"Controller", "Controller", "Handkontroll", "H\xc3\xa5ndkontroll", "Ohjain", "Ovlada\xc4\x8d", "Kontroller"},
    {"press a key", "Taste dr\xc3\xbc""cken", "tryck p\xc3\xa5 en tangent", "trykk p\xc3\xa5 en tast", "paina n\xc3\xa4pp\xc3\xa4int\xc3\xa4", "stiskni kl\xc3\xa1vesu", "nyomj meg egy gombot"},
    {"press a button", "Knopf dr\xc3\xbc""cken", "tryck p\xc3\xa5 en knapp", "trykk p\xc3\xa5 en knapp", "paina painiketta", "stiskni tla\xc4\x8d\xc3\xadtko", "nyomj meg egy gombot"},
    {"Forward", "Vorw\xc3\xa4rts", "Fram\xc3\xa5t", "Fremover", "Eteenp\xc3\xa4in", "Dop\xc5\x99""edu", "El\xc5\x91re"},
    {"Backward", "R\xc3\xbc""ckw\xc3\xa4rts", "Bak\xc3\xa5t", "Bakover", "Taaksep\xc3\xa4in", "Dozadu", "H\xc3\xa1tra"},
    {"Left", "Links", "V\xc3\xa4nster", "Venstre", "Vasemmalle", "Doleva", "Balra"},
    {"Right", "Rechts", "H\xc3\xb6ger", "H\xc3\xb8yre", "Oikealle", "Doprava", "Jobbra"},
    {"Jump", "Springen", "Hoppa", "Hopp", "Hypp\xc3\xa4\xc3\xa4", "Skok", "Ugr\xc3\xa1s"},
    {"Stop the horse", "Pferd anhalten", "Stanna h\xc3\xa4sten", "Stopp hesten", "Pys\xc3\xa4yt\xc3\xa4 hevonen", "Zastavit kon\xc4\x9b", "L\xc3\xb3 meg\xc3\xa1ll\xc3\xadt\xc3\xa1sa"},
    {"Sprint", "Sprinten", "Spring", "Spurt", "Juokse", "B\xc4\x9bh", "Fut\xc3\xa1s"},
    {"Use, talk", "Benutzen, reden", "Anv\xc3\xa4nd, prata", "Bruk, snakk", "K\xc3\xa4yt\xc3\xa4, puhu", "Pou\xc5\xbe\xc3\xadt, mluvit", "Haszn\xc3\xa1lat, besz\xc3\xa9""d"},
    {"Go back", "Zur\xc3\xbc""ck", "G\xc3\xa5 tillbaka", "G\xc3\xa5 tilbake", "Takaisin", "Zp\xc4\x9bt", "Vissza"},
    {"Windows", "Fenster", "F\xc3\xb6nster", "Vinduer", "Ikkunat", "Okna", "Ablakok"},
    {"Previous page", "Vorige Seite", "F\xc3\xb6reg\xc3\xa5""ende sida", "Forrige side", "Edellinen sivu", "P\xc5\x99""edchoz\xc3\xad strana", "El\xc5\x91z\xc5\x91 oldal"},
    {"Next page", "N\xc3\xa4""chste Seite", "N\xc3\xa4sta sida", "Neste side", "Seuraava sivu", "Dal\xc5\xa1\xc3\xad strana", "K\xc3\xb6vetkez\xc5\x91 oldal"},
    {"Centre camera", "Kamera ausrichten", "Centrera kameran", "Sentrer kamera", "Keskit\xc3\xa4 kamera", "Vyst\xc5\x99""edit kameru", "Kamera k\xc3\xb6z\xc3\xa9pre"},
    {"Completed quests", "Erledigte Aufgaben", "Avklarade uppdrag", "Fullf\xc3\xb8rte oppgaver", "Suoritetut teht\xc3\xa4v\xc3\xa4t", "Spln\xc4\x9bn\xc3\xa9 \xc3\xbakoly", "Teljes\xc3\xadtett feladatok"},
    {"Current quests", "Aktuelle Aufgaben", "Aktuella uppdrag", "Aktuelle oppgaver", "Nykyiset teht\xc3\xa4v\xc3\xa4t", "Aktu\xc3\xa1ln\xc3\xad \xc3\xbakoly", "Aktu\xc3\xa1lis feladatok"},
    {"How do you want to play?", "Wie m\xc3\xb6""chtest du spielen?", "Hur vill du spela?", "Hvordan vil du spille?", "Miten haluat pelata?", "Jak chce\xc5\xa1 hr\xc3\xa1t?", "Hogyan szeretn\xc3\xa9l j\xc3\xa1tszani?"},
    {"Modern: sprint with a key", "Modern: Sprint per Taste", "Modern: spurta med en knapp", "Moderne: spurt med en tast", "Moderni: juokse n\xc3\xa4pp\xc3\xa4imell\xc3\xa4", "Modern\xc3\xad: b\xc4\x9bh kl\xc3\xa1vesou", "Modern: fut\xc3\xa1s gombbal"},
    {"Original: as it used to be", "Original: so wie fr\xc3\xbcher", "Original: som f\xc3\xb6rr", "Original: som f\xc3\xb8r", "Alkuper\xc3\xa4inen: kuten ennen", "P\xc5\xafvodn\xc3\xad: jako d\xc5\x99\xc3\xadve", "Eredeti: mint r\xc3\xa9gen"},
    {"Mouse", "Maus", "Mus", "Mus", "Hiiri", "My\xc5\xa1", "Eg\xc3\xa9r"},
    {"Back", "Zur\xc3\xbc""ck", "Tillbaka", "Tilbake", "Takaisin", "Zp\xc4\x9bt", "Vissza"},
};
static Uint8 *table;
static size_t table_size;
static int language;

static Uint32 number_at(size_t place)
{
    Uint32 number = 0;
    if (place + sizeof number <= table_size)
        memcpy(&number, table + place, sizeof number);
    return number;
}

static bool find(const char *key, char *text, size_t size)
{
    size_t place = HEADER, length = strlen(key);
    while (table && place + ENTRY + sizeof(Uint32) < table_size) {
        size_t key_size = number_at(place + ENTRY), start = place + ENTRY + sizeof(Uint32);
        size_t text_size = number_at(start + key_size), text_start = start + key_size + sizeof(Uint32);
        if (start + key_size > table_size || text_start + text_size > table_size)
            return false;
        if (key_size == length && !memcmp(table + start, key, length)) {
            SDL_strlcpy(text, (const char *)table + text_start, SDL_min(size, text_size + 1));
            return true;
        }
        place = text_start + text_size;
    }
    return false;
}

static void load(void)
{
    static bool loaded;
    char options[64];
    if (loaded)
        return;
    loaded = true;
    table = SDL_LoadFile(TEXTS, &table_size);
    if (!find("OPTIONS", options, sizeof options))
        return;
    for (int i = 0; i < LANGUAGES; i++)
        if (!strcmp(options, names[i]))
            language = i;
    log_line("words: language %d", language);
}

int words_language(void)
{
    load();
    return language;
}

const char *word(word_t number)
{
    load();
    return words[number][language];
}

bool words_find(const char *key, char *text, size_t size)
{
    load();
    return find(key, text, size);
}

const char *word_of_game(const char *key, const char *otherwise)
{
    static char texts[4][96];
    static int turn;
    char *text = texts[turn = (turn + 1) % 4];
    load();
    return find(key, text, sizeof texts[0]) ? text : otherwise;
}
