"""Reserve room at the bottom of a hidden KWin, as the panel of a desktop does, see `tools/play.py --panel`."""
import os
import sys

import gi

gi.require_version("Gtk", "3.0")
gi.require_version("GtkLayerShell", "0.1")
from gi.repository import Gtk, GtkLayerShell  # noqa: E402

if os.environ.get("SEASON_RIDERS_HIDDEN") != "kwin":
    sys.exit("the panel is only for a hidden KWin")
height = int(sys.argv[1])
window = Gtk.Window()
window.set_size_request(-1, height)
GtkLayerShell.init_for_window(window)
GtkLayerShell.set_layer(window, GtkLayerShell.Layer.TOP)
for edge in (GtkLayerShell.Edge.LEFT, GtkLayerShell.Edge.RIGHT, GtkLayerShell.Edge.BOTTOM):
    GtkLayerShell.set_anchor(window, edge, True)
GtkLayerShell.set_exclusive_zone(window, height)
window.show_all()
os.close(2)
Gtk.main()
