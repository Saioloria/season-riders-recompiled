#include "texts.h"

#include <SDL3/SDL.h>
#include <stdint.h>
#include <string.h>

#include "font_pictures.h"
#include "log.h"
#include "mods.h"
#include "options.h"
#include "settings.h"
#include "system.h"
#include "words.h"

#define FILE_NAME "Word.pxw"
#define HEADER 16
#define NUMBERS 8
#define LONGEST 8192
#define KEY 128
#define RULES 72

typedef struct {
    const char *from, *to;
} rule_t;

static const rule_t rules[][RULES] = {
    {{"Click on the map to enlarge it.", "Press {map} to enlarge the map, or click on it."},
     {"Click on it again to close.", "Do the same again to close it."},
     {"You can also open/close the map by pressing M.", ""},
     {"to turn it into the cursor.", "to take it."},
     {"makes that item the cursor.", "takes it into your hand."},
     {"move the cursor to", "move it to"},
     {"If the cursor turns purple when you move over", "If it turns purple when you move it over"},
     {"If the cursor turns green when you move over", "If it turns green when you move it over"},
     {"click again and", "press {click} again and"},
     {"you simply click on the item you want and drag it to your inventory", "you simply take the item you want with {click} and put it into your inventory with {click}"},
     {"To sell items drag them", "To sell items, move them"},
     {"and click on one of the horses", "and choose one of the horses"},
     {"If you click on the OK button", "If you choose OK"},
     {"icons that you can click on:", "icons that you can choose:"},
     {"To shop, click on the", "To shop, press {click} at the"},
     {"Move the hand over the glitter and click there to save.", "Go to the glitter and press {click} to save."},
     {"with the keyboard and the camera with the mouse", "like this, and the camera with {camera}"},
     {"with the keyboard.", "like this:"},
     {"You control the camera by moving the cursor to the edge of the screen.", "You turn the camera with {camera}."},
     {"\nTIP: If you want to move the camera quickly, press and hold the right mouse button and the camera will start moving as soon as you move the cursor.", ""},
     {"Move the cursor over them until it turns into a balloon with an exclamation point (if it is grayed out you are too far away", "Go close to them (if the sign is faint, you are too far away"},
     {"Move the cursor over it until it turns into a balloon with an exclamation mark (if it is greyed out you are too far away", "Go close to them (if the sign is faint, you are too far away"},
     {"the cursor turns into a hand.", "a hand or {click} appears."},
     {"Clicking on it will start", "This starts"},
     {"If the cursor turns into a saddle when moved over a horse,", "If a saddle or {click} appears at a horse,"},
     {"or dismount if seated", "and {get_off} to dismount if seated"},
     {"Press W once", "Press {faster} once"},
     {"Click on the exclamation point to open", "Open the exclamation point for"},
     {"Click on the exclamation mark to open", "Open the exclamation mark for"},
     {"Click on the left mouse button", "Press {click}"}, {"the left mouse button", "{click}"},
     {"Left-click on the mouse", "Press {click}"}, {"Left-clicking on", "{click} on"},
     {"left-clicking on", "pressing {click} on"}, {"Left-click", "{click}"}, {"pressing Space", "pressing {jump}"},
     {"the Space bar", "{jump}"}, {"Space:", "{jump}"}, {"pressing M.", "pressing {map}."}},
    {{"Klicke in deinem Inventar auf das Futter, das du deinem Pferd geben möchtest, damit es sich in den Cursor verwandelt.", "Nimm das Futter, das du deinem Pferd geben möchtest, mit {click} aus deinem Inventar."},
     {"Klicke mit der linken Maustaste in deinem Inventar auf das Futter, das du deinem Pferd geben möchtest, damit es sich in den Cursor verwandelt.", "Nimm das Futter, das du deinem Pferd geben möchtest, mit {click} aus deinem Inventar."},
     {"Bewege den Cursor jetzt zu den", "Bewege sie jetzt zu den"},
     {"Bewege dann den Cursor zum", "Bewege ihn dann zum"},
     {"Bewege den Cursor zum", "Bewege es zum"},
     {"klicke noch einmal", "drücke noch einmal {click}"},
     {"klicke noch mal", "drücke noch einmal {click}"},
     {"klicke erneut", "drücke erneut {click}"},
     {"anklickst, verwandelt er sich in den Cursor.", "auswählst, nimmst du ihn in die Hand."},
     {"anklickst, verwandelt sich der Cursor in den jeweiligen Gegenstand.", "auswählst, nimmst du ihn in die Hand."},
     {"indem du mit der Maus Gegenstände", "indem du Gegenstände"},
     {"indem du sie mit der Maus in", "indem du sie in"},
     {"klickst du einfach darauf und ziehst ihn in dein Inventar.", "nimmst du ihn einfach mit {click} und legst ihn mit {click} in dein Inventar."},
     {"Durch Anklicken kannst du sie vergrößern.", "Mit {map} oder einem Klick darauf kannst du sie vergrößern."},
     {"Zum Schließen erneut anklicken.", "Zum Schließen das Gleiche noch einmal."},
     {"Du kannst die Karte auch öffnen/schließen, indem du die Taste „M“ drückst.", ""},
     {"Du kannst die Karte auch öffnen/schließen, indem du die Taste M drückst.", ""},
     {"klickst dort ein Pferd an.", "wählst dort ein Pferd aus."},
     {"klickst dort ein anderes Pferd an.", "wählst dort ein anderes Pferd aus."},
     {"Wenn du auf „Okay“ klickst,", "Wenn du „Okay“ wählst,"},
     {"die du anklicken kannst.", "die du auswählen kannst."},
     {"Bewege die Hand zu der glitzernden Stelle und klicke darauf, um abzuspeichern.", "Geh zu der glitzernden Stelle und drücke {click}, um abzuspeichern."},
     {"Zum Einkaufen klickst du auf die Kasse", "Zum Einkaufen drückst du {click} an der Kasse"},
     {"Klicke auf „Ja“", "Wähle „Ja“"},
     {"mit der Tastatur.", "so:"},
     {"Du kontrollierst die Perspektive, indem du den Cursor bewegst.", "Die Kamera drehst du mit {camera}."},
     {"Du änderst die Perspektive, indem du den Cursor zum Bildschirmrand bewegst.", "Die Kamera drehst du mit {camera}."},
     {"Du kontrollierst die Perspektive, indem du den Cursor zur Bildschirmkante bewegst.", "Die Kamera drehst du mit {camera}."},
     {"\nTIPP: Wenn du die Perspektive schnell wechseln möchtest, halte die rechte Maustaste gedrückt und deine Perspektive verändert sich, sobald du den Cursor bewegst.", ""},
     {" TIPP: Wenn du die Perspektive schnell wechseln möchtest, halte die rechte Maustaste gedrückt und deine Perspektive verändert sich, sobald du den Cursor bewegst.", ""},
     {" TIPP: Wenn du die Perspektive schnell ändern möchtest, halte die rechte Maustaste gedrückt und deine Perspektive verändert sich, sobald du den Cursor bewegst.", ""},
     {"Bewege den Mauszeiger darüber, bis er sich in eine Sprechblase mit einem Ausrufezeichen verwandelt (wenn das grau erscheint, bist du noch zu weit weg", "Geh nah an sie heran (ist das Zeichen blass, bist du noch zu weit weg"},
     {"Bewege den Cursor darüber, bis er sich in eine Sprechblase mit einem Ausrufezeichen verwandelt (wenn das grau erscheint, bist du noch zu weit weg", "Geh nah an sie heran (ist das Zeichen blass, bist du noch zu weit weg"},
     {"Bewege den Mauszeiger darüber, bis es sich in eine Sprechblase mit einem Ausrufezeichen verwandelt (wenn es grau unterlegt ist, bist du noch zu weit weg", "Geh nah an sie heran (ist das Zeichen blass, bist du noch zu weit weg"},
     {"Drücke dann auf die linke Maustaste", "Drücke dann {click}"},
     {"auf die linke Maustaste drücken", "{click} drücken"},
     {"verwandelt sich der Cursor in eine Hand.", "erscheint eine Hand oder {click}."},
     {"Wenn du den Cursor über ein Pferd bewegst und er verwandelt sich in einen Sattel,", "Wenn an einem Pferd ein Sattel oder {click} erscheint,"},
     {"Wenn du den Cursor über ein Pferd bewegst und dieser sich in einen Sattel verwandelt,", "Wenn an einem Pferd ein Sattel oder {click} erscheint,"},
     {"Durch Klicken mit der linken Maustaste", "Mit {click}"},
     {"bzw. absteigen (wenn", "und mit {get_off} absteigen (wenn"},
     {"auf „W“", "{faster}"},
     {"Wenn du mit der Maus links klickst,", "Wenn du {click} drückst,"},
     {"Wenn du links klickst,", "Wenn du {click} drückst,"},
     {"Wenn du mit der linken Maustaste klickst,", "Wenn du {click} drückst,"},
     {"Klicke auf die Ausrufezeichen, die links unten auf dem Bildschirm erscheinen, um ein neues Tutorial zu öffnen.", "Hinter jedem Ausrufezeichen links unten auf dem Bildschirm steckt ein neues Tutorial."},
     {"Klicke auf die Ausrufezeichen, die links unten auf deinem Bildschirm erscheinen, um ein neues Tutorial zu öffnen.", "Hinter jedem Ausrufezeichen links unten auf dem Bildschirm steckt ein neues Tutorial."},
     {"Klicke auf das Ausrufezeichen, um ein neues Tutorial zu öffnen.", "Hinter jedem Ausrufezeichen steckt ein neues Tutorial."},
     {"der linken Maustaste", "{click}"}, {"die linke Maustaste", "{click}"}, {"die rechte Maustaste", "{camera}"},
     {" Leertaste:", "\n{jump}"}, {"Leertaste:", "{jump}"}, {"die Leertaste", "{jump}"}, {"die Taste „M“", "{map}"}, {"die Taste M", "{map}"}},
    {{"Din muspekare blir till exempel ett äpple om", "Du tar till exempel ett äpple i handen om"},
     {"Muspekaren blir till exempel ett äpple om", "Du tar till exempel ett äpple i handen om"},
     {"Din muspekare blir en", "Du tar en"},
     {"Muspekaren blir en", "Du tar en"},
     {"borste om du", "borste i handen om du"},
     {"skyffel när du", "skyffel i handen när du"},
     {"spade när du", "spade i handen när du"},
     {"hink när du", "hink i handen när du"},
     {"När din muspekare får en grön ram kan du klicka på brunnen", "När den får en grön ram kan du trycka {click} vid brunnen"},
     {"När muspekaren får en grön ram kan du klicka på brunnen", "När den får en grön ram kan du trycka {click} vid brunnen"},
     {"När din muspekare får en grön ram kan du klicka för", "När det blir en grön ram kan du trycka {click} för"},
     {"När muspekaren får en grön ram kan du klicka för", "När det blir en grön ram kan du trycka {click} för"},
     {"när din muspekare får en grön ram.", "när den får en grön ram."},
     {"när muspekaren får en grön ram.", "när den får en grön ram."},
     {"Om din muspekare blir grön när du för den över", "Om föremålet blir grönt när du för det till"},
     {"Om din muspekare får en grön ram när du för den över", "Om föremålet får en grön ram när du för det till"},
     {"Om muspekaren får en grön ram när du för den över", "Om föremålet får en grön ram när du för det till"},
     {"För att spara för du muspekaren över skimret och klickar.", "För att spara går du till skimret och trycker {click}."},
     {"klicka på föremålet och dra det till din ryggsäck.", "ta det med {click} och lägg det i din ryggsäck med {click}."},
     {"kan du dra föremålet från", "kan du flytta det från"},
     {"med tangentbordet.", "så här:"},
     {"genom att flytta muspekaren till skärmens kant.", "med {camera}."},
     {"\nTips: Om du vill flytta kameran snabbt, klicka och håll in höger musknapp.", ""},
     {"Om du flyttar muspekaren över personen blir muspekaren en vit pratbubbla.", "Gå nära personen, då syns ett tecken."},
     {"kommer muspekaren att se ut som en hand.", "syns en hand eller {click}."},
     {"Klicka på vänster musknapp", "Tryck på {click}"},
     {"Om muspekaren ser ut som en sadel när du för den över en av hästarna,", "Om en sadel eller {click} syns vid en av hästarna,"},
     {"För att sitta av, klickar du också på vänster musknapp", "För att sitta av trycker du på {get_off}"},
     {"Klicka flera gånger på W", "Tryck flera gånger på {faster}"},
     {"Om du då klickar W en gång", "Om du då trycker på {faster} en gång"},
     {"Vänsterklicka i fönstret", "Tryck på {click}"},
     {"Klicka på det gröna utropstecknet i det vänstra hörnet för att öppna ett instruktionsfönster.", "Bakom det gröna utropstecknet i det vänstra hörnet finns nästa instruktion."},
     {"Vänsterklicka på", "Tryck {click} på"},
     {"vänster musknapp", "{click}"}, {"höger musknapp", "{camera}"}, {"vänsterklickar", "klickar {click}"},
     {"vänsterklicka", "klicka {click}"}, {"Mellanslag:", "{jump}"}, {"mellanslagstangenten", "{jump}"},
     {"klicka på M.", "klicka på {map}."}},
    {{"for å gjøre den om til en markør.", "for å ta den i hånden."},
     {"vil denne bli til en markør.", "tar du den i hånden."},
     {"Så flytter du markøren til", "Så flytter du den til"},
     {"Hvis markøren blir grønn", "Hvis den blir grønn"},
     {"Når markøren blir grønn, klikker du en gang til", "Når den blir grønn, trykker du {click} en gang til"},
     {"blir grønt, klikker du igjen", "blir grønt, trykker du {click} igjen"},
     {"For å lagre beveger du bare musa over stjerneglitteret og lagrer.", "For å lagre går du bare til stjerneglitteret og trykker {click}."},
     {"med tastaturet, og kameraet med musa.", "slik, og kameraet med {camera}."},
     {"Du kontrollerer kameraet ved å bevege markøren til ytterkanten av skjermen.", "Du dreier kameraet med {camera}."},
     {"\nTIPS: Hvis du vil bevege kameraet hurtig, trykker du høyre museknapp og holder den nede.", ""},
     {" Da vil kameraet begynne å bevege seg så snart du beveger på markøren.", ""},
     {"Beveg markøren over dem til det dukker opp en boble med et utropstegn i (hvis den ikke er tydelig, og liksom gråfarget, er det fordi du er for langt unna", "Gå nær dem (er tegnet svakt, er du for langt unna"},
     {"vil markøren bli til en hånd.", "dukker det opp en hånd eller {click}."},
     {"Klikk på venstre museknapp", "Trykk {click}"},
     {"Ved å klikke vil en aksjonsbarre komme til syne.", "Da kommer en aksjonsbarre til syne."},
     {"Hvis markøren blir til en sal når du beveger den over en hest,", "Hvis en sal eller {click} dukker opp ved en hest,"},
     {"eller stige av hesten", "og {get_off} for å stige av hesten"},
     {"Venstreklikk på musa", "Trykk {click}"},
     {"Trykk på utropstegnet for å åpne en ny hjelpetekst.", "Bak utropstegnet er det en ny hjelpetekst."},
     {"venstre museknapp", "{click}"}, {"høyre museknapp", "{camera}"}, {"venstreklikker", "klikker {click}"},
     {"venstreklikke", "klikke {click}"}, {"Venstreklikk", "Klikk {click}"}, {"Mellomromstasten:", "{jump}"},
     {"Space (mellomroms)-tasten", "{jump}"}, {"mellomromstasten (Space)", "{jump}"}, {"trykke M.", "trykke {map}."}},
    {{"siirrä kursori hevosen suun kohdalle.", "vie se hevosen suun kohdalle."},
     {"siirrä kursori tallissa olevaan", "vie se tallissa olevaan"},
     {"Raahaa aina kyseinen tavara hiirellä", "Vie aina kyseinen tavara"},
     {"Vie kursori kimaltavaan kohtaan ja napsauta tallentaaksesi pelin.", "Mene kimaltavaan kohtaan ja paina {click} tallentaaksesi pelin."},
     {"napsauta esinettä ja vedä se reppuusi", "ota esine painamalla {click} ja siirrä se reppuusi"},
     {"seuraavia näppäimiä käyttämällä.", "näin:"},
     {"Kamera liikkuu, kun viet kursorin ruudun reunaan.", "Kamera kääntyy näin: {camera}."},
     {"\nNEUVO: Paina oikea hiiripainike pohjaan, niin kamera liikkuu kursorin liikkeiden mukana.", ""},
     {"\nVINKKI! Paina oikea hiiripainike pohjaan, niin kamera liikkuu kursorin liikkeiden mukana.", ""},
     {"Siirrä kursori lähemmäs ihmistä, kunnes se muuttuu huutomerkillä merkityksi puhekuplaksi.", "Mene ihmisen lähelle, niin näet merkin."},
     {"Kursori muuttuu kädeksi aina,", "Käsi tai {click} näkyy aina,"},
     {"Napsauta hiiren vasenta painiketta", "Paina {click}"},
     {"Jos kursori muuttuu hevosen kohdalla satulaksi,", "Jos hevosen kohdalla näkyy satula tai {click},"},
     {"Klikkaa vasenta hiiripainiketta", "Paina {click}"},
     {"tai laskeutuaksesi alas", "ja {get_off} laskeutuaksesi alas"},
     {"W-näppäintä", "{faster}"},
     {"Klikkaa ohje auki ja lue neuvot.", "Avaa ohje ja lue neuvot."},
     {"napsauttamalla vasenta hiiripainiketta", "painamalla {click}"},
     {"Pidä vasen hiiripainike alas painettuna ja vedä", "Vedä"},
     {"Pidä vasen hiiripainike alas painettuna ja siirrä", "Siirrä"},
     {"Vapauta vasen hiiripainike", "Paina {click}"}, {"vapauta vasen hiiripainike", "paina {click}"}, {"Vapauta hiiripainike", "Paina {click}"},
     {"vasen hiiripainike", "{click}"}, {"vasenta hiiripainiketta", "{click}"}, {"hiiren vasenta painiketta", "{click}"},
     {"vasemmalla hiiripainikkeella", "{click}"}, {"oikea hiiripainike", "{camera}"}, {"Välilyönti:", "{jump}"},
     {"välilyöntipainiketta", "{jump}"}, {"M-näppäintä", "{map}"}},
    {{"znovu klikni, a tím", "znovu stiskni {click}, a tím"},
     {"Pokud se kurzor zbarví do zelena, když ukazuješ na nějakou postavu, koně nebo místo,", "Pokud se předmět zbarví do zelena, když jsi u nějaké postavy, koně nebo místa,"},
     {"Najeď kurzorem na fialovou záři a klikni", "Jdi k fialové záři a stiskni"},
     {"že přetáhneš požadovaný", "že přesuneš požadovaný"},
     {"přetáhni ho ze", "přesuň ho ze"},
     {"se ovládá klávesnicí a kamera (úhel pohledu) myší.", "se ovládá takto a kamera (úhel pohledu) pomocí {camera}."},
     {"Ovládej kameru pohybem kurzoru na okraji obrazovky.", "Kameru otáčíš pomocí {camera}."},
     {"\nTIP: Pokud chceš, aby se kamera pohybovala rychle, podrž pravé tlačítko myši.", ""},
     {" Kamera se pak bude hýbat podel toho, jak budeš hýbat kurzorem.", ""},
     {" Kamera se pak bude hýbat podle toho, jak budeš hýbat kurzorem.", ""},
     {"Přejeď kurzorem přes ně, až se objeví bublina s vykřičníkem (pokud je šedá, jsi příliš daleko", "Jdi blízko k nim (pokud je znak bledý, jsi příliš daleko"},
     {"kurzor se změní v obrázek ruky.", "objeví se ruka nebo {click}."},
     {"Pokud myší ukážeš na koně a kurzor se změní v sedlo,", "Pokud se u koně objeví sedlo nebo {click},"},
     {"Pokud chceš další radu, klikni na vykřičník.", "Další rada je za vykřičníkem."},
     {"nebo naopak sesednout,", "a pomocí {get_off} sesednout,"},
     {"Klikni levým tlačítkem myši,", "Stiskni {click},"},
     {"Klikni na vykřičník, když budeš chtít otevřít další radu.", "Další rada je za vykřičníkem."},
     {"levého tlačítka myši", "{click}"}, {"levé tlačítko myši", "{click}"}, {"levého tlačítka", "{click}"},
     {"levým tlačítkem myši", "{click}"}, {"pravé tlačítko myši", "{camera}"}, {"Mezerník:", "{jump}"}, {"mezerníku", "{jump}"}, {"tlačítka M.", "{map}."}},
    {{"az kurzorra vált.", "a kezedbe veszed."},
     {"hogy kurzorra váltson.", "hogy a kezedbe vedd."},
     {"a kurzor átvált erre a tárgyra.", "a kezedbe veszed."},
     {"megjelenik a kurzor.", "a kezedbe veszed."},
     {"Most mozgasd a kurzort", "Most vidd"},
     {"Most a kurzort mozgasd", "Most vidd"},
     {"Mozgasd a kurzort", "Vidd"},
     {"A mentéshez húzd a kezet a csillogás felé, és kattints.", "A mentéshez menj a csillogáshoz, és nyomd meg: {click}."},
     {"a billentyűzet segítségével irányíthatod.", "így irányíthatod:"},
     {"A kamerát a képernyő szélei felé irányítva mozgathatod.", "A kamerát ezzel fordíthatod: {camera}."},
     {"\nTipp: A jobb egérgombot lenyomva tartva a kamera olyan gyorsan mozdul, amilyen gyorsan a kurzort vezeted.", ""},
     {"\nTIPP: A jobb egérgombot lenyomva tartva a kamera olyan gyorsan mozdul, amilyen gyorsan a kurzort vezeted.", ""},
     {"Vidd felé a kurzort, amíg meg nem jelenik a buborék a felkiáltójellel (ha elszürkül, túl messzire húztad a kurzort – vidd közelebb!).", "Menj közel hozzájuk (ha a jel halvány, túl messze vagy)."},
     {"Vidd felé a kurzort, amíg meg nem jelenik a buborék a felkiáltójellel (ha elszürkül, túl messzire húztad a kurzort - vidd közelebb!).", "Menj közel hozzájuk (ha a jel halvány, túl messze vagy)."},
     {"Kattints a bal egérgombbal.", "Nyomd meg: {click}."},
     {"a kurzor kézzé változik.", "egy kéz vagy {click} jelenik meg."},
     {"A bal egérgombbal kattintva", "A {click} gombbal"},
     {"a bal egérgombbal kattintva", "a {click} gombbal"},
     {"Ha rákattintasz,", "Ezzel"},
     {"Ha a kurzor a ló felé mozgatva nyereggé változik,", "Ha a lónál nyereg vagy {click} jelenik meg,"},
     {"illetve így szállhatsz le", "illetve a {get_off} gombbal szállhatsz le"},
     {"nyomd meg a W gombot", "nyomd meg: {faster}"},
     {"A felkiáltójelre kattintva nyithatsz meg egy új próbát.", "A felkiáltójel mögött új próba vár."},
     {"bal egérgomb", "{click} gomb"}, {"Bal egérgomb", "{click} gomb"}, {"jobb egérgomb", "{camera} gomb"}, {"Szóköz:", "{jump}"},
     {"szóközbillentyűvel", "{jump} gombbal"}, {"Az M ", "{map} "}},
};

static const struct {
    char letter;
    const char *function;
} letters[] = {{'W', "forward"}, {'S', "back"}, {'A', "left"}, {'D', "right"}, {'X', "brake"}}, riding[] = {{'W', "faster"}, {'S', "slower"}, {'A', "left"}, {'D', "right"}, {'X', "brake"}};

typedef struct {
    char *text;
    size_t used, size;
} output_t;

static void add(output_t *output, const char *text, size_t length)
{
    if (output->used + length >= output->size)
        return;
    memcpy(output->text + output->used, text, length);
    output->used += length;
    output->text[output->used] = 0;
}

static void add_symbol(output_t *output, const char *function, size_t length)
{
    char name[16];
    SDL_strlcpy(name, function, SDL_min(length + 1, sizeof name));
    const char *symbol = font_pictures_symbol(name);
    add(output, symbol, strlen(symbol));
}

static void add_replacement(output_t *output, const char *text)
{
    while (*text) {
        const char *end = *text == '{' ? strchr(text, '}') : NULL;
        if (end)
            add_symbol(output, text + 1, (size_t)(end - text) - 1);
        else
            add(output, text, 1);
        text = end ? end + 1 : text + 1;
    }
}

static size_t replace_letter(output_t *output, const char *text, bool rides)
{
    if (!text[0] || (text[1] != ':' && text[1] != '.'))
        return 0;
    for (size_t i = 0; i < SDL_arraysize(letters); i++) {
        if (letters[i].letter != text[0])
            continue;
        const char *function = rides ? riding[i].function : letters[i].function;
        add_symbol(output, function, strlen(function));
        return 2;
    }
    return 0;
}

static size_t replace_inside(output_t *output, const char *text, bool rides)
{
    size_t before = output->used;
    if (!text[1] || text[2] != ':' || text[3] != ' ')
        return 0;
    add(output, "\n", 1);
    if (replace_letter(output, text + 1, rides))
        return 3;
    output->used = before;
    output->text[before] = 0;
    return 0;
}

static size_t replace_words(output_t *output, int language, const char *text)
{
    for (int i = 0; i < RULES && rules[language][i].from; i++) {
        const rule_t *rule = &rules[language][i];
        size_t length = strlen(rule->from);
        if (strncmp(text, rule->from, length))
            continue;
        add_replacement(output, rule->to);
        return length;
    }
    return 0;
}

bool texts_replace(int language, const char *key, const char *text, char *result, size_t size)
{
    output_t output = {result, 0, size};
    bool changed = false, starts_line = true;
    result[0] = 0;
    if (language < 0 || language >= (int)SDL_arraysize(rules) || !strstr(key, "Tutorial") || strstr(key, "_Header"))
        return false;
    while (*text) {
        bool rides = strstr(key, "Riding") != NULL;
        size_t taken = starts_line ? replace_letter(&output, text, rides) : *text == ' ' ? replace_inside(&output, text, rides) : 0;
        if (!taken)
            taken = replace_words(&output, language, text);
        changed |= taken != 0;
        starts_line = !taken && *text == '\n';
        if (!taken)
            add(&output, text, 1);
        text += taken ? taken : 1;
    }
    return changed;
}

static uint32_t number_at(const Uint8 *data)
{
    uint32_t number;
    memcpy(&number, data, sizeof number);
    return number;
}

static void write_part(SDL_IOStream *file, const void *data, size_t size)
{
    SDL_WriteIO(file, data, size);
}

static bool copy_text(const Uint8 *data, size_t size, size_t *at)
{
    if (*at + sizeof(uint32_t) > size)
        return false;
    uint32_t length = number_at(data + *at);
    *at += sizeof length + length;
    return *at <= size;
}

static int write_texts(SDL_IOStream *file, const Uint8 *data, size_t size)
{
    static char text[LONGEST], result[LONGEST];
    char key[KEY];
    int changed = 0;
    size_t at = HEADER;
    write_part(file, data, HEADER);
    while (at + NUMBERS < size) {
        size_t start = at, key_at = at + NUMBERS, text_at = key_at;
        at = key_at;
        if (!copy_text(data, size, &text_at) || (at = text_at, !copy_text(data, size, &at)))
            return -1;
        uint32_t key_length = number_at(data + key_at), length = number_at(data + text_at);
        bool fits = key_length < sizeof key && length < sizeof text;
        if (fits) {
            memcpy(key, data + key_at + sizeof key_length, key_length);
            memcpy(text, data + text_at + sizeof length, length);
            key[key_length] = text[length] = 0;
        }
        if (!fits || !texts_replace(words_language(), key, text, result, sizeof result)) {
            write_part(file, data + start, at - start);
            continue;
        }
        uint32_t new_length = (uint32_t)strlen(result);
        write_part(file, data + start, text_at - start);
        write_part(file, &new_length, sizeof new_length);
        write_part(file, result, new_length);
        changed++;
    }
    write_part(file, data + at, size - at);
    return changed;
}

bool texts_make(const char *name, const char *path)
{
    size_t length = strlen(name), size;
    if (options.original || length < strlen(FILE_NAME) || SDL_strcasecmp(name + length - strlen(FILE_NAME), FILE_NAME))
        return false;
    char chosen[MAX_PATH];
    Uint8 *data = SDL_LoadFile(words_file(name, chosen, sizeof chosen), &size);
    mods_load(".");
    data = mods_change_texts(data, &size, settings_languages[words_language() + 1]);
    SDL_IOStream *file = data && size > HEADER ? SDL_IOFromFile(path, "wb") : NULL;
    int changed = file ? write_texts(file, data, size) : -1;
    bool written = file && SDL_CloseIO(file);
    SDL_free(data);
    log_line("texts: %d with pictures of keys and buttons", changed);
    if (file && (changed < 0 || !written))
        SDL_RemovePath(path);
    return changed >= 0 && written;
}
