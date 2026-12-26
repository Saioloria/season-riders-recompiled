#include "phrases.h"

#include <SDL3/SDL.h>

speech_t phrases_speech;

static const char *const phrases[PHRASES][SPEECHES] = {
    {"Losreiten", "Ride"},
    {"Disc laden", "Load disc"},
    {"Noch nicht spielbar", "Not playable yet"},
    {"Ein neues Spiel beginnen", "Start a new game"},
    {"Weiter mit %s, %s", "Continue with %s, %s"},
    {"%s ist noch nicht da", "%s is not here yet"},
    {"%s ist eingelesen, das Programm dafür fehlt noch", "%s is read, its program is still to come"},
    {"Wird eingelesen, %d %%", "Reading, %d %%"},
    {"Schritte ansehen", "Show the steps"},
    {"Spielstände", "Saves"},
    {"Ton", "Sound"},
    {"Bild", "Picture"},
    {"Steuerung", "Controls"},
    {"Sprache", "Language"},
    {"Disc", "Disc"},
    {"Licht", "Light"},
    {"Über", "About"},
    {"Beenden", "Quit"},
    {"Schließen", "Close"},
    {"Zurück", "Back"},
    {"an", "on"},
    {"aus", "off"},
    {"Spiel im Vollbild", "Game in fullscreen"},
    {"Größe des Fensters", "Size of the window"},
    {"Verbesserungen", "Improvements"},
    {"Aus heißt: Das Spiel läuft wie auf der Disc, ohne Controller und mit 800 x 600.",
     "Off means: the game runs as on the disc, without controllers and in 800 x 600."},
    {"Launcher im Vollbild", "Launcher in fullscreen"},
    {"Musik", "Music"},
    {"Effekte", "Effects"},
    {"Laufen und Kamera", "Walking and camera"},
    {"modern", "modern"},
    {"wie im Original", "as in the original"},
    {"Kameratempo", "Camera speed"},
    {"Kamera umkehren", "Invert camera"},
    {"Sticks tauschen", "Swap sticks"},
    {"Vibration", "Vibration"},
    {"Tasten belegen", "Change keys"},
    {"Controller belegen", "Change buttons"},
    {"Taste drücken", "Press a key"},
    {"Knopf drücken", "Press a button"},
    {"Vorwärts", "Forward"},
    {"Rückwärts", "Backward"},
    {"Links", "Left"},
    {"Rechts", "Right"},
    {"Springen", "Jump"},
    {"Anhalten", "Stop"},
    {"Sprinten", "Sprint"},
    {"Menü", "Menu"},
    {"Karte", "Map"},
    {"Benutzen", "Use"},
    {"Schließen", "Close"},
    {"Fenster", "Windows"},
    {"Vorige Seite", "Previous page"},
    {"Nächste Seite", "Next page"},
    {"Kamera nach hinten", "Camera behind"},
    {"Sprache im Spiel", "Language in the game"},
    {"Sprache im Launcher", "Language of the launcher"},
    {"Lade erst eine Disc, dann stehen hier die Sprachen des Spiels.",
     "Load a disc first, then the languages of the game appear here."},
    {"Noch kein Spielstand", "No saved game yet"},
    {"Der erste entsteht, sobald du in %s speicherst.", "The first one appears as soon as you save in %s."},
    {"Sichern", "Back up"},
    {"Gesichert als %s", "Backed up as %s"},
    {"Das Sichern hat nicht geklappt", "The backup did not work"},
    {"Ordner öffnen", "Open folder"},
    {"Zum Hauptmenü des Spiels", "To the game's main menu"},
    {"Spielbereit", "Ready"},
    {"Eingelesen, noch nicht spielbar", "Read, not playable yet"},
    {"Disc fehlt", "No disc"},
    {"Disc laden", "Load disc"},
    {"Neu einlesen", "Read again"},
    {"Entladen", "Unload"},
    {"%s ist entladen. Die Kopie lässt sich zurückholen, bis du neu lädst.", "%s is unloaded. The copy can be put back until you load it again."},
    {"Entladen hat nicht geklappt. Läuft das Spiel noch?", "Unloading did not work. Is the game still running?"},
    {"Entladene Kopie zurückholen", "Put the unloaded copy back"},
    {"Du brauchst deine eigene Disc oder ein Abbild davon.", "You need your own disc or an image of it."},
    {"Woher soll %s kommen?", "Where does %s come from?"},
    {"Laufwerk %s", "Drive %s"},
    {"ISO- oder ZIP-Datei wählen", "Choose an ISO or ZIP file"},
    {"Ordner wählen", "Choose a folder"},
    {"Disc lesen", "Read the disc"},
    {"Spiel übersetzen", "Translate the game"},
    {"Programm bauen", "Build the program"},
    {"Abbrechen", "Cancel"},
    {"%s ist bereit", "%s is ready"},
    {"%s ist eingelesen. Spielbar wird es, sobald unser Programm dafür fertig ist.",
     "%s is read. It becomes playable as soon as our program for it is done."},
    {"Weitere Disc laden", "Load another disc"},
    {"Nochmal versuchen", "Try again"},
    {"Das ist keine der vier bekannten Discs, oder eine unbekannte Fassung.",
     "This is none of the four known discs, or an unknown version."},
    {"Hier liegt kein Spiel. Gesucht wird ein ISO, ein ZIP oder der Ordner der Disc.",
     "There is no game here. It takes an ISO, a ZIP or the folder of the disc."},
    {"Die Disc oder die Datei lässt sich nicht vollständig lesen.", "The disc or file cannot be read completely."},
    {"Es ist zu wenig Platz auf der Festplatte. Zwei Gigabyte sollten frei sein.",
     "There is not enough space on the drive. Two gigabytes should be free."},
    {"Das Übersetzen hat nicht geklappt.", "The translation did not work."},
    {"Das Programm ließ sich nicht bauen.", "The program could not be built."},
    {"Das Einlesen geht im Moment nur im Projektordner, nach make setup.",
     "For now discs can only be read inside the project folder, after make setup."},
    {"Es hat nicht geklappt: %s", "It did not work: %s"},
    {"Abgebrochen. Es wurde nichts verändert.", "Cancelled. Nothing was changed."},
    {"Inoffizielles Fanprojekt. Es gehört nicht zu Star Stable Entertainment.",
     "Unofficial fan project, not affiliated with Star Stable Entertainment."},
    {"Es sind keine Spieldateien dabei. Du brauchst deine eigenen Discs.",
     "No game files are included. You need your own discs."},
    {"Freie Software unter der GPL 3 oder neuer, ohne Gewähr.", "Free software under the GPL 3 or later, without warranty."},
    {"Danke an fthomys. Ohne The Found Expedition, ReSettlered und Hero's Tail Recompiled gäbe es dieses Projekt nicht.",
     "Thanks to fthomys. Without The Found Expedition, ReSettlered and Hero's Tail Recompiled this project would not exist."},
    {"Mit pcrecomp, SDL3 und stb. Freie Modelle und Texturen von Poly Haven, Knopfbilder von Kenney, der Reiter nach Fotos von Eadweard Muybridge, 1878.",
     "With pcrecomp, SDL3 and stb. Free models and textures by Poly Haven, button pictures by Kenney, the rider after photographs by Eadweard Muybridge, 1878."},
    {"Ordner mit Einstellungen", "Folder with settings"},
    {"Fassung %s", "Version %s"},
    {"%s wird gestartet", "Starting %s"},
    {"%s ließ sich nicht starten", "%s could not be started"},
    {"%s hat sich unerwartet beendet. Das Protokoll liegt im Ordner mit den Einstellungen.",
     "%s ended unexpectedly. The log is in the folder with the settings."},
    {"Eine Disc wird gerade eingelesen.", "A disc is being read."},
    {"Weiter einlesen", "Keep reading"},
    {"Trotzdem beenden", "Quit anyway"},
};

const char *phrase(phrase_t number)
{
    return phrases[number][phrases_speech];
}

const char *phrases_date(long long time)
{
    static const char *const months[SPEECHES][12] = {
        {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober", "November", "Dezember"},
        {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"},
    };
    static char text[64];
    SDL_DateTime date;
    if (!SDL_TimeToDateTime(time, &date, true))
        return "";
    SDL_snprintf(text, sizeof text, phrases_speech == SPEECH_GERMAN ? "%d. %s %d, %02d:%02d" : "%d %s %d, %02d:%02d", date.day,
                 months[phrases_speech][date.month - 1], date.year, date.hour, date.minute);
    return text;
}

void phrases_guess(void)
{
    SDL_Locale **locales = SDL_GetPreferredLocales(NULL);
    phrases_speech = locales && locales[0] && !SDL_strncmp(locales[0]->language, "de", 2) ? SPEECH_GERMAN : SPEECH_ENGLISH;
    SDL_free(locales);
}
