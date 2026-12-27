#include "words.h"

#include "phrases.h"

static const char *const words[WORDS][SPEECHES] = {
    {"Installieren", "Install"},
    {"Ordner", "Folder"},
    {"Symbol auf dem Desktop", "Icon on the desktop"},
    {"Eintrag im Startmenü", "Entry in the Start menu"},
    {"Eintrag bei den Programmen", "Entry with the other programs"},
    {"Beenden", "Quit"},
    {"an", "on"},
    {"aus", "off"},
    {"Wird installiert", "Installing"},
    {"Abbrechen", "Stop"},
    {"Fertig", "Ready"},
    {"Jetzt fehlt nur noch deine Disc. Der Launcher fragt danach.", "All that is missing is your disc. The launcher asks for it."},
    {"Launcher öffnen", "Open the launcher"},
    {"Schließen", "Close"},
    {"Das hat nicht geklappt", "That did not work"},
    {"Noch einmal", "Try again"},
    {"Auf diesem Laufwerk ist zu wenig Platz.", "There is not enough space on this drive."},
    {"In diesen Ordner darf nicht geschrieben werden.", "This folder cannot be written to."},
    {"Diese Datei ist beschädigt. Lade sie noch einmal herunter.", "This file is damaged. Please download it again."},
    {"Abgebrochen. Es ist nichts zurückgeblieben.", "Stopped. Nothing was left behind."},
    {"In diesem Programm steckt noch kein Launcher.", "There is no launcher in this program yet."},
    {"Der Launcher ist noch offen. Schließe ihn bitte zuerst.", "The launcher is still open. Please close it first."},
    {"Entfernen?", "Remove?"},
    {"Der Launcher wird entfernt. Deine Spielstände und Einstellungen bleiben.", "The launcher will be removed. Your saves and settings stay."},
    {"Ja, entfernen", "Yes, remove"},
    {"Behalten", "Keep"},
    {"Entfernt", "Removed"},
    {"Deine Spielstände und Einstellungen sind noch da.", "Your saves and settings are still there."},
    {"Zieh das Hufeisen in den Ordner", "Drag the horseshoe into the folder"},
    {"oder drück Enter", "or press Enter"},
    {"Programme", "Applications"},
    {"Aktualisieren", "Update"},
    {"Für dieses System gibt es noch kein Programm. Das hier ist nur ein Blick auf das Fenster.",
     "There is no program for this system yet. This is only a look at the window."},
};

const char *tell(word_t word)
{
    return words[word][phrases_speech];
}
