#include "words.h"

#include "phrases.h"

static const char *const words[WORDS][SPEECHES] = {
    {"Installieren", "Install"},
    {"Ordner", "Folder"},
    {"Symbol auf dem Desktop", "Icon on the desktop"},
    {"Eintrag im Startmenü", "Entry in the Start menu"},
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
    {"Der Launcher wird entfernt. Deine Spielstände, Einstellungen und eingelesenen Spiele bleiben.", "The launcher will be removed. Your saves, settings and prepared games stay."},
    {"Ja, entfernen", "Yes, remove"},
    {"Behalten", "Keep"},
    {"Entfernt", "Removed"},
    {"Spielstände, Einstellungen und eingelesene Spiele sind noch da. Die Spiele liegen in %LOCALAPPDATA%\\Season Riders Recompiled.", "Saves, settings and prepared games are still there. The games are in %LOCALAPPDATA%\\Season Riders Recompiled."},
    {"Zieh das Hufeisen in den Ordner,", "Drag the horseshoe into the folder,"},
    {"oder drück Enter", "or press Enter"},
    {"Programme", "Applications"},
    {"Aktualisieren", "Update"},
    {"Für dieses System gibt es noch kein Programm. Das hier ist nur ein Blick auf das Fenster.",
     "There is no program for this system yet. This is only a look at the window."},
    {"Jetzt installieren", "Install now"},
    {"Jetzt aktualisieren", "Update now"},
    {"Wird entfernt", "Removing"},
};

const char *said(word_t word)
{
    return words[word][phrases_speech];
}
