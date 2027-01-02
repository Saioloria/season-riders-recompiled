#include "words.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "log.h"
#include "mods.h"
#include "settings.h"
#include "system.h"

#define LANGUAGES 7
#define HEADER 16
#define ENTRY 8
#define MAX_FILE 512
#define LONGEST_KEY 128
#define OWN_WORDS_FILE "Data" FOLDER_MARK "Word.pxw"

static const char *const names[LANGUAGES] = {"Options", "Optionen", "Alternativ", "Valg", "Valinnat", "Nastaven\xc3\xad", "Be\xc3\xa1ll\xc3\xadt\xc3\xa1sok"};
static const char *const words[WORDS][LANGUAGES] = {
    {"Controls", "Steuerung", "Kontroller", "Kontroller", "Ohjaus", "Ovl\xc3\xa1""d\xc3\xa1n\xc3\xad", "Ir\xc3\xa1ny\xc3\xadt\xc3\xa1s"},
    {"modern", "modern", "modern", "moderne", "moderni", "modern\xc3\xad", "modern"},
    {"original", "original", "original", "original", "alkuper\xc3\xa4inen", "p\xc5\xafvodn\xc3\xad", "eredeti"},
    {"Controller sensitivity", "Empfindlichkeit Pad", "Känslighet kontroll", "Følsomhet kontroller", "Ohjaimen herkkyys", "Citlivost ovladače", "Pad érzékenysége"},
    {"Invert camera", "Kamera umkehren", "Invertera kamera", "Inverter kamera", "K\xc3\xa4\xc3\xa4nn\xc3\xa4 kamera", "Obr\xc3\xa1tit kameru", "Ford\xc3\xadtott kamera"},
    {"Left-handed sticks", "Linkshänder-Sticks", "Vänsterhänta spakar", "Venstrehendte stikker", "Vasenkätisen tatit", "Páčky pro leváky", "Balkezes karok"},
    {"Vibration", "Vibration", "Vibration", "Vibrasjon", "V\xc3\xa4rin\xc3\xa4", "Vibrace", "Rezg\xc3\xa9s"},
    {"on", "an", "p\xc3\xa5", "p\xc3\xa5", "p\xc3\xa4\xc3\xa4ll\xc3\xa4", "zapnuto", "be"},
    {"off", "aus", "av", "av", "pois", "vypnuto", "ki"},
    {"fullscreen", "Vollbild", "helsk\xc3\xa4rm", "fullskjerm", "koko n\xc3\xa4ytt\xc3\xb6", "cel\xc3\xa1 obrazovka", "teljes k\xc3\xa9perny\xc5\x91"},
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
    {"Original: as it used to be", "Original: so wie früher", "Original: som förr", "Original: som før", "Original: kuten ennen", "Original: jako dříve", "Original: mint régen"},
    {"Nostalgia: sharp and wide", "Nostalgie: scharf und breit", "Nostalgi: skarpt och brett", "Nostalgi: skarpt og bredt", "Nostalgia: terävä ja leveä", "Nostalgie: ostře a široce", "Nosztalgia: éles és széles"},
    {"Remastered: new textures", "Remastered: neue Texturen", "Remastered: nya texturer", "Remastered: nye teksturer", "Remastered: uudet pinnat", "Remastered: nové textury", "Remastered: új textúrák"},
    {"Mouse", "Maus", "Mus", "Mus", "Hiiri", "My\xc5\xa1", "Eg\xc3\xa9r"},
    {"Back", "Zur\xc3\xbc""ck", "Tillbaka", "Tilbake", "Takaisin", "Zp\xc4\x9bt", "Vissza"},
    {"Picture", "Bild", "Bild", "Bilde", "Kuva", "Obraz", "Kép"},
    {"Sound", "Ton", "Ljud", "Lyd", "Ääni", "Zvuk", "Hang"},
    {"Language", "Sprache", "Språk", "Språk", "Kieli", "Jazyk", "Nyelv"},
    {"Autosave", "Automatisch speichern", "Spara automatiskt", "Lagre automatisk", "Automaattitallennus", "Automaticky ukládat", "Automatikus mentés"},
    {"Buttons", "Knopfbilder", "Knappbilder", "Knappebilder", "Painikkeet", "Tlačítka", "Gombképek"},
    {"auto", "auto", "auto", "auto", "auto", "auto", "auto"},
    {"Button colours", "Knopffarben", "Knappfärger", "Knappefarger", "Painikevärit", "Barvy tlačítek", "Gombok színe"},
    {"white", "weiß", "vita", "hvite", "valkoiset", "bílé", "fehér"},
    {"coloured", "farbig", "färgade", "fargede", "värilliset", "barevné", "színes"},
    {"Wheel menu", "Radmenü", "Hjulmeny", "Hjulmeny", "Pyörävalikko", "Kruhové menu", "Körmenü"},
    {"Rider", "Reiterin", "Ryttare", "Rytter", "Ratsastaja", "Jezdkyně", "Lovas"},
    {"Horse", "Pferd", "Häst", "Hest", "Hevonen", "Kůň", "Ló"},
    {"Help", "Hilfe", "Hjälp", "Hjelp", "Ohje", "Nápověda", "Súgó"},
    {"Smooth edges", "Kantenglättung", "Mjuka kanter", "Myke kanter", "Pehmeät reunat", "Vyhlazení hran", "Élsimítás"},
    {"Textures", "Texturen", "Texturer", "Teksturer", "Tekstuurit", "Textury", "Textúrák"},
    {"Hold for the wheel menu", "Halten für das Radmenü", "Håll in för hjulmenyn", "Hold inne for hjulmenyen", "Pidä pohjassa: pyörävalikko", "Podrž pro kruhové menu", "Tartsd nyomva a körmenühöz"},
    {"loading", "lädt", "laddar", "laster", "ladataan", "načítá se", "betöltés"},
    {"Load textures again", "Texturen neu laden", "Läs in texturerna igen", "Last teksturene på nytt", "Lataa tekstuurit uudelleen", "Načíst textury znovu", "Textúrák újratöltése"},
    {"no packs yet", "noch keine", "inga ännu", "ingen ennå", "ei vielä", "zatím žádné", "még nincs"},
    {"FPS limit", "FPS-Limit", "FPS-gräns", "FPS-grense", "FPS-raja", "Limit FPS", "FPS-korlát"},
    {"FPS display", "FPS-Anzeige", "FPS-visning", "FPS-visning", "FPS-näyttö", "Zobrazení FPS", "FPS-kijelző"},
    {"monitor", "Monitor", "skärm", "skjerm", "näyttö", "monitor", "monitor"},
    {"unlimited", "unbegrenzt", "obegränsad", "ubegrenset", "rajoittamaton", "bez omezení", "korlátlan"},
    {"Quality", "Qualität", "Kvalitet", "Kvalitet", "Laatu", "Kvalita", "Minőség"},
    {"low", "niedrig", "låg", "lav", "matala", "nízká", "alacsony"},
    {"medium", "mittel", "medel", "middels", "keskitaso", "střední", "közepes"},
    {"high", "hoch", "hög", "høy", "korkea", "vysoká", "magas"},
    {"very high", "sehr hoch", "mycket hög", "svært høy", "huippu", "velmi vysoká", "nagyon magas"},
    {"Resolution", "Auflösung", "Upplösning", "Oppløsning", "Tarkkuus", "Rozlišení", "Felbontás"},
    {"Mouse sensitivity", "Empfindlichkeit Maus", "Känslighet mus", "Følsomhet mus", "Hiiren herkkyys", "Citlivost myši", "Egér érzékenysége"},
    {"details", "Details", "detaljer", "detaljer", "tiedot", "podrobnosti", "részletek"},
    {"In the menu", "Im Menü", "I menyn", "I menyen", "Valikossa", "V nabídce", "A menüben"},
    {"On the horse", "Auf dem Pferd", "Till häst", "Til hest", "Ratsailla", "V sedle", "Lóháton"},
    {"On foot", "Zu Fuß", "Till fots", "Til fots", "Jalan", "Pěšky", "Gyalog"},
    {"HUD bar", "HUD-Leiste", "HUD-fält", "HUD-linje", "HUD-palkki", "HUD lišta", "HUD sáv"},
    {"Filter", "Filter", "Filter", "Filter", "Suodatin", "Filtr", "Szűrő"},
    {"Light", "Licht", "Ljus", "Lys", "Valo", "Světlo", "Fény"},
    {"Shadows", "Schatten", "Skuggor", "Skygger", "Varjot", "Stíny", "Árnyékok"},
    {"Grass", "Gras", "Gräs", "Gress", "Ruoho", "Tráva", "Fű"},
    {"Wind", "Wind", "Vind", "Vind", "Tuuli", "Vítr", "Szél"},
    {"Tracks", "Spuren", "Spår", "Spor", "Jäljet", "Stopy", "Nyomok"},
    {"Snow", "Schnee", "Snö", "Snø", "Lumi", "Sníh", "Hó"},
    {"Water", "Wasser", "Vatten", "Vann", "Vesi", "Voda", "Víz"},
    {"Lamps", "Laternen", "Lyktor", "Lykter", "Lyhdyt", "Lucerny", "Lámpások"},
    {"In the air", "In der Luft", "I luften", "I luften", "Ilmassa", "Ve vzduchu", "A levegőben"},
    {"as before", "wie früher", "som förr", "som før", "kuten ennen", "jako dřív", "mint régen"},
    {"fade", "verblassen", "bleknar", "blekner", "haalistuvat", "mizí", "halványulnak"},
    {"stay", "bleiben", "stannar", "blir", "pysyvät", "zůstávají", "megmaradnak"},
    {"Own choice", "Eigene Wahl", "Eget val", "Eget valg", "Oma valinta", "Vlastní volba", "Saját"},
    {"Ride faster", "Schneller reiten", "Rid snabbare", "Ri fortere", "Ratsasta nopeammin", "Jet rychleji", "Gyorsabban"},
    {"Ride slower", "Langsamer reiten", "Rid långsammare", "Ri saktere", "Ratsasta hitaammin", "Jet pomaleji", "Lassabban"},
    {"Stop hard, rear", "Hart bremsen, steigen", "Tvärstanna, stegra", "Bråstopp, steile", "Pysäytä, takajaloille", "Zastavit, vzepnout", "Megállás, ágaskodás"},
    {"borderless", "randlos", "ramlöst", "rammeløst", "reunaton", "bez okrajů", "keret nélkül"},
    {"Dock at the edge", "Dock am Rand", "Dock vid kanten", "Dock ved kanten", "Dock reunassa", "Dock u okraje", "Dock a szélen"},
    {"light", "leicht", "lätt", "lett", "kevyt", "lehké", "enyhe"},
    {"Trackpad sensitivity", "Empfindlichkeit Trackpad", "Känslighet styrplatta", "Følsomhet styreflate", "Ohjauslevyn herkkyys", "Citlivost trackpadu", "Érintőpad érzékenysége"},
    {"Mode", "Modus", "Läge", "Modus", "Tila", "Režim", "Mód"},
    {"window", "Fenster", "fönster", "vindu", "ikkuna", "okno", "ablak"},
    {"Style", "Stil", "Stil", "Stil", "Tyyli", "Styl", "Stílus"},
    {"Effects", "Effekte", "Effekter", "Effekter", "Tehosteet", "Efekty", "Effektek"},
    {"Each effect", "Effekte einzeln", "Varje effekt", "Hver effekt", "Yksittäiset tehosteet", "Jednotlivé efekty", "Egyes effektek"},
    {"Graphics", "Grafik", "Grafik", "Grafikk", "Grafiikka", "Grafika", "Grafika"},
    {"Display", "Anzeige", "Skärm", "Skjerm", "Näyttö", "Zobrazení", "Megjelenítés"},
    {"Game", "Spiel", "Spel", "Spill", "Peli", "Hra", "Játék"},
    {"Aspect ratio", "Bildformat", "Bildformat", "Bildeformat", "Kuvasuhde", "Poměr stran", "Képarány"},
    {"Reset this page", "Seite zurücksetzen", "Återställ sidan", "Tilbakestill siden", "Palauta oletukset", "Obnovit výchozí", "Alaphelyzet"},
    {"Apply", "Übernehmen", "Använd", "Bruk", "Ota käyttöön", "Použít", "Alkalmazás"},
    {"Applied", "Übernommen", "Används nu", "Tatt i bruk", "Otettu käyttöön", "Použito", "Alkalmazva"},
    {"Apply the changes?", "Änderungen übernehmen?", "Använda ändringarna?", "Bruke endringene?", "Otetaanko käyttöön?", "Použít změny?", "Alkalmazod a változásokat?"},
    {"Yes", "Ja", "Ja", "Ja", "Kyllä", "Ano", "Igen"},
    {"No", "Nein", "Nej", "Nei", "Ei", "Ne", "Nem"},
    {"ultra", "ultra", "ultra", "ultra", "ultra", "ultra", "ultra"},
    {"Keybinds", "Tastenbelegung", "Tangenter", "Taster", "Näppäimet", "Klávesy", "Billentyűk"},
    {"Filter and weather", "Filter und Wetter", "Filter och väder", "Filter og vær", "Suodatin ja sää", "Filtr a počasí", "Szűrő és időjárás"},
    {"season", "Jahreszeit", "årstid", "årstid", "vuodenaika", "roční období", "évszak"},
    {"nostalgia", "Nostalgie", "nostalgi", "nostalgi", "nostalgia", "nostalgie", "nosztalgia"},
    {"Filter strength", "Filterstärke", "Filterstyrka", "Filterstyrke", "Suodattimen teho", "Síla filtru", "Szűrő ereje"},
    {"Rain", "Regen", "Regn", "Regn", "Sade", "Déšť", "Eső"},
    {"strong", "stark", "kraftigt", "kraftig", "rankka", "silný", "erős"},
    {"Bloom", "Bloom", "Bloom", "Bloom", "Bloom", "Bloom", "Bloom"},
    {"Sun rays", "Sonnenstrahlen", "Solstrålar", "Solstråler", "Auringonsäteet", "Sluneční paprsky", "Napsugarak"},
    {"Vignette", "Vignette", "Vinjett", "Vignett", "Vinjetti", "Vinětace", "Vignetta"},
    {"Depth of field", "Tiefenunschärfe", "Skärpedjup", "Dybdeskarphet", "Syväterävyys", "Hloubka ostrosti", "Mélységélesség"},
    {"Computer test", "Computertest", "Datortest", "Datatest", "Tietokonetesti", "Test počítače", "Géptesztelés"},
    {"start", "starten", "starta", "start", "aloita", "spustit", "indítás"},
    {"in the game", "im Spiel", "i spelet", "i spillet", "pelissä", "ve hře", "a játékban"},
    {"Preparing shaders", "Shader werden vorbereitet", "Förbereder shaders", "Forbereder shadere", "Valmistellaan varjostimia", "Příprava shaderů", "Shaderek előkészítése"},
    {"Only the first time and after a new graphics driver", "Nur beim ersten Mal und nach einem neuen Grafiktreiber", "Bara första gången och efter en ny grafikdrivrutin", "Bare første gang og etter en ny grafikkdriver",
     "Vain ensimmäisellä kerralla ja uuden grafiikka-ajurin jälkeen", "Jen poprvé a po novém ovladači grafiky", "Csak először és új grafikus illesztőprogram után"},
    {"Hold to skip", "Halten: überspringen", "Håll in: hoppa över", "Hold inne: hopp over", "Pidä pohjassa: ohita", "Podrž: přeskočit", "Tartsd nyomva: kihagyás"},
    {"Keep sprinting", "Weiter sprinten", "Fortsätt springa", "Fortsett spurten", "Jatka juoksua", "Běžet dál", "Futás tovább"},
    {"Nostalgia", "Nostalgie", "Nostalgi", "Nostalgi", "Nostalgia", "Nostalgie", "Nosztalgia"},
    {"test", "Test", "test", "test", "testi", "test", "teszt"},
    {"Game saved", "Spiel gespeichert", "Spelet är sparat", "Spillet er lagret", "Peli tallennettu", "Hra je uložena", "Játék mentve"},
    {"Dead zone", "Totzone", "Dödzon", "Dødsone", "Kuollut alue", "Mrtvá zóna", "Holtzóna"},
    {"normal", "normal", "normal", "normal", "normaali", "normální", "normál"},
    {"large", "groß", "stor", "stor", "suuri", "velká", "nagy"},
    {"small", "klein", "liten", "liten", "pieni", "malá", "kicsi"},
    {"Larger texts", "Größere Texte", "Större text", "Større tekst", "Suuremmat tekstit", "Větší texty", "Nagyobb szöveg"},
    {"Bar with controller", "Leiste mit Controller", "Fält med handkontroll", "Linje med kontroller", "Palkki ohjaimella", "Lišta s ovladačem", "Sáv kontrollerrel"},
    {"Controller: riding", "Controller: Reiten", "Handkontroll: ridning", "Kontroller: riding", "Ohjain: ratsastus", "Ovladač: jízda", "Kontroller: lovaglás"},
    {"Controller: menus", "Controller: Menüs", "Handkontroll: menyer", "Kontroller: menyer", "Ohjain: valikot", "Ovladač: nabídky", "Kontroller: menük"},
    {"Music Volume", "Lautstärke Musik", "Musikvolym", "Musikkvolum", "Musiikin voimakkuus", "Hlasitost hudby", "Zene hangereje"},
    {"Effects Volume", "Lautstärke Effekte", "Effektvolym", "Effektvolum", "Tehosteiden voimakkuus", "Hlasitost efektů", "Effektek hangereje"},
    {"No quests here yet", "Hier sind noch keine Aufgaben", "Inga uppdrag här ännu", "Ingen oppdrag her ennå", "Täällä ei ole vielä tehtäviä", "Zatím tu nejsou žádné úkoly", "Itt még nincsenek feladatok"},
    {"Hints", "Hinweise", "Tips", "Tips", "Vihjeet", "Tipy", "Tippek"},
    {"Saved in your Pictures folder", "Im Ordner Bilder gespeichert", "Sparad i mappen Bilder", "Lagret i mappen Bilder", "Tallennettu Kuvat-kansioon", "Uloženo do složky Obrázky", "Mentve a Képek mappába"},
    {"The picture was not saved", "Das Bild wurde nicht gespeichert", "Bilden sparades inte", "Bildet ble ikke lagret", "Kuvaa ei tallennettu", "Obrázek se neuložil", "A kép nem lett elmentve"},
    {"Speech bubbles", "Sprechblasen", "Pratbubblor", "Snakkebobler", "Puhekuplat", "Bubliny", "Szövegbuborék"},
    {"comic", "Comic", "serie", "tegneserie", "sarjakuva", "komiks", "képregény"},
    {"normal", "normal", "normal", "vanlig", "tavallinen", "běžné", "normál"},
    {"Saving is not possible now", "Speichern geht gerade nicht", "Det går inte att spara nu", "Du kan ikke lagre nå", "Nyt ei voi tallentaa", "Teď nelze uložit hru", "Most nem lehet menteni"},
    {"Controller: extras", "Controller: Extras", "Handkontroll: extra", "Kontroller: ekstra", "Ohjain: lisät", "Ovladač: další", "Kontroller: extrák"},
    {"Picture without the bar", "Foto ohne Leiste", "Bild utan fält", "Bilde uten linje", "Kuva ilman palkkia", "Fotka bez lišty", "Kép sáv nélkül"},
    {"Change the picture", "Bild wechseln", "Byt bild", "Bytt bilde", "Vaihda kuvaa", "Změnit obraz", "Kép váltása"},
    {"Bag", "Tasche", "Väska", "Veske", "Laukku", "Brašna", "Táska"},
    {"Paused. Click here to continue", "Pause. Zum Weiterspielen hier klicken", "Pausat. Klicka här för att fortsätta", "Pause. Klikk her for å fortsette", "Tauko. Jatka napsauttamalla tästä", "Pauza. Pokračujte kliknutím sem", "Szünet. Kattints ide a folytatáshoz"},
    {"In use", "Belegt", "Används", "I bruk", "Käytössä", "Obsazeno", "Foglalt"},
    {"Use it anyway", "Trotzdem nehmen", "Använd ändå", "Bruk likevel", "Käytä silti", "Přesto použít", "Mégis ezt"},
    {"Cancel", "Abbrechen", "Avbryt", "Avbryt", "Peruuta", "Zrušit", "Mégse"},
    {"not bound", "nicht belegt", "ej vald", "ikke valgt", "ei valittu", "nepřiřazeno", "nincs megadva"},
};
static Uint8 *table, *table_before;
static size_t table_size, size_before;
static int language;
static bool loaded;
static const char *const own_names[LANGUAGES] = {"English", "Deutsch", "Svenska", "Norsk", "Suomi", "Čeština", "Magyar"};

const char *words_file(const char *name, char *path, size_t size)
{
    const char *file = strrchr(name, FOLDER_MARK[0]);
    SDL_snprintf(path, size, "languages/%s/%s", settings_languages[settings.language], file ? file + 1 : name);
    return settings.language && SDL_GetPathInfo(path, NULL) ? path : name;
}

static Uint32 number_in(const Uint8 *data, size_t size, size_t place)
{
    Uint32 number = 0;
    if (place + sizeof number <= size)
        memcpy(&number, data + place, sizeof number);
    return number;
}

static Uint32 number_at(size_t place)
{
    return number_in(table, table_size, place);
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
    char options[64], path[MAX_FILE];
    if (loaded)
        return;
    loaded = true;
    SDL_free(table);
    language = 0;
    table = SDL_LoadFile(words_file(OWN_WORDS_FILE, path, sizeof path), &table_size);
    if (!find("OPTIONS", options, sizeof options))
        return;
    for (int i = 0; i < LANGUAGES; i++)
        if (!strcmp(options, names[i]))
            language = i;
    mods_load(".");
    table = mods_change_texts(table, &table_size, settings_languages[language + 1]);
    log_line("words: language %d", language);
}

int words_language(void)
{
    load();
    return language;
}

const char *words_language_name(void)
{
    return own_names[words_language()];
}

bool words_next_language(int step)
{
    char path[MAX_FILE];
    int before = words_language(), next = before;
    do {
        next = (next + step + LANGUAGES) % LANGUAGES;
        SDL_snprintf(path, sizeof path, "languages/%s/Word.pxw", settings_languages[next + 1]);
    } while (next != before && !SDL_GetPathInfo(path, NULL));
    if (next == before)
        return false;
    settings.language = next + 1;
    SDL_free(table_before);
    table_before = table;
    size_before = table_size;
    table = NULL;
    loaded = false;
    load();
    return true;
}

bool words_translate(const char *before, char *now, size_t size)
{
    char key[LONGEST_KEY];
    size_t place = HEADER, length = strlen(before);
    while (length && table_before && place + ENTRY + sizeof(Uint32) < size_before) {
        size_t key_size = number_in(table_before, size_before, place + ENTRY), start = place + ENTRY + sizeof(Uint32);
        size_t text_size = number_in(table_before, size_before, start + key_size), text_start = start + key_size + sizeof(Uint32);
        if (start + key_size > size_before || text_start + text_size > size_before)
            return false;
        if (text_size == length && key_size < sizeof key && !memcmp(table_before + text_start, before, length)) {
            SDL_strlcpy(key, (const char *)table_before + start, key_size + 1);
            return find(key, now, size);
        }
        place = text_start + text_size;
    }
    return false;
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
