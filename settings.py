"""Einzige Quelle der Einstellungen: (Schlüssel, Standard, deutsch, englisch)."""
DESIGNS = "small | medium | large | rings | tubes | city | batteries | digital"
ANCHORS = "after_left | left_edge | before_start | after_apps | before_tray"
SETTINGS = [
    ("language", "auto", "Sprache [auto | de | en]", "Language [auto | de | en]"),
    ("design", "medium", f"Design [{DESIGNS}]", f"Design [{DESIGNS}]"),
    ("color5h", "22E6FF", "Farbe für 5 Stunden (Hex)", "Color for 5 hours (hex)"),
    ("color7d", "A46BFF", "Farbe für 7 Tage (Hex)", "Color for 7 days (hex)"),
    ("warn", True, "Ab warnAt orange, ab alertAt rot (0 = immer die eigenen Farben)", "Orange from warnAt, red from alertAt (0 = always your own colors)"),
    ("warnAt", 75, "Orange ab (%)", "Orange from (%)"),
    ("alertAt", 90, "Rot ab (%)", "Red from (%)"),
    ("minutes", 5, "Werte abfragen alle (Minuten), 0 = nur lesen, was Claude Code selbst speichert", "Refresh every (minutes), 0 = only read what Claude Code stores itself"),
    ("claudePath", "", "Pfad zu claude.exe, leer = automatisch suchen", "Path to claude.exe, empty = find it automatically"),
    ("anchor", "before_tray", f"Position [{ANCHORS}]", f"Position [{ANCHORS}]"),
    ("offsetX", 0, "Versatz waagerecht (px), auch mit Strg + Ziehen", "Horizontal offset (px), Ctrl + drag works too"),
    ("offsetY", 0, "Versatz senkrecht (px)", "Vertical offset (px)"),
    ("monitor", 1, "Monitor (1 = Hauptmonitor)", "Monitor (1 = main monitor)"),
    ("margin", 2, "Abstand oben und unten (px), größer = kleineres Feld", "Margin top and bottom (px), larger = smaller panel"),
    ("spacing", 8, "Abstand zu den Nachbarn (px)", "Distance to neighbours (px)"),
    ("autoShrink", True, "Bei Platzmangel das Design Small nehmen", "Use the Small design when space is tight"),
    ("backdrop", "auto", "Hintergrund [auto | 0-100], auto = durchsichtig, auf heller Taskleiste dunkel, sonst Deckkraft in %", "Background [auto | 0-100], auto = transparent, dark on a light taskbar, otherwise opacity in %"),
    ("glow", 100, "Stärke des Neonlichts (%, 0-200)", "Neon light strength (%, 0-200)"),
    ("corner", 4, "Eckenradius (px)", "Corner radius (px)"),
    ("infoCard", True, "Infokarte beim Darüberfahren", "Info card on hover"),
    ("hideFullscreen", True, "Bei Vollbild ausblenden", "Hide in fullscreen"),
    ("fps", 12, "Bilder pro Sekunde (2-30)", "Frames per second (2-30)"),
]


def cpp():
    q = lambda s: 'L"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'
    rows = []
    for key, default, de, en in SETTINGS:
        is_int = isinstance(default, int)
        rows.append(f"    {{{q(key)}, {str(is_int).lower()}, {int(default) if is_int else 0}, {q('' if is_int else default)}, {q(de)}, {q(en)}}},")
    return "\n".join(rows)
