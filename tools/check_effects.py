"""Checks the effects of Remastered+ in hidden runs: every combination, flicker, turning away and back, riding.

    py tools\\check_effects.py light=3 shadows=3 --saves build\\saves

Each effect is drawn alone, in a pair with each other one, and all together. The folder for --saves holds one folder of saved games for each game. Pictures and a table go to build/effects.
"""
import argparse
import itertools
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

from play import play

ROOT = Path(__file__).resolve().parent.parent
GAMES = "autumn", "winter", "spring", "summer"
PLACES = {"autumn": ("ScarecrowHill", "Valdale", "Firgrove", "RiverHouse"), "winter": ("CapePoint_Village", "PineHill_Village", "SecretGrove", "Meander_Village"),
          "spring": ("Rockville_Stables", "Final", "Dressage", "PlayerReturnStartPosition"), "summer": ("Rockville_Stables", "Final", "Dressage", "PlayerReturnStartPosition")}
CLEARLY = 24
SMALL = 480, 270
FILMS = {"stand": (4.0, 0.5, ()), "turn": (6.0, 1.0, ((5.5, "down 1"), *((6.0 + i / 20, "drag 12 0") for i in range(10)), *((6.5 + i / 20, "drag -12 0") for i in range(10)))),
         "ride": (10.0, 1.0, ((7.3, "up 1"), (7.5, "press 0x11"), (11.5, "release 0x11")))}


def combinations(effects):
    names = list(effects)
    pairs = [pair for pair in itertools.combinations(names, 2)] if len(names) > 2 else []
    everything = [tuple(names)] if len(names) > 1 else []
    return [(name,) for name in names] + pairs + everything


def looks(effects, chosen):
    return "looks original_plus " + " ".join(f"{name} {effects[name]}" for name in chosen)


def still_script(effects, choices):
    lines, now = ["0 move 640 300", "0.4 looks original_plus"], 3.5
    for chosen in choices:
        lines += [f"{now:.2f} {looks(effects, chosen)}", f"{now + 0.4:.2f} compare {'+'.join(chosen)}"]
        now += 0.7
    return lines, now + 0.5


def film_script(effects, chosen):
    lines = [(0.0, "move 640 300"), (0.4, looks(effects, chosen) if chosen else "looks original_plus")]
    for name, (at, seconds, steps) in FILMS.items():
        lines += [(at, f"film {seconds}"), *steps]
    lines += [(5.4, "shot before"), (7.2, "shot after")]
    return [f"{at:.2f} {step}" for at, step in sorted(lines, key=lambda line: line[0])], 12.0


def place_script(game, effects):
    lines, now = ["0 move 640 300", f"0.4 {looks(effects, effects)}"], 3.2
    for place in PLACES[game]:
        lines += [f'{now:.2f} script global/Horse.SetOrientationByObject("global/WarpPoints/{place}");', f"{now + 1.0:.2f} press 0x11", f"{now + 1.6:.2f} release 0x11", f"{now + 3.4:.2f} compare {place}"]
        now += 3.8
    return lines, now + 0.5


def run(game, saves, name, script, folder, graphics, size):
    lines, seconds = script
    where = folder / f"{game}-{name}"
    where.mkdir(parents=True, exist_ok=True)
    (where / "script.txt").write_text("\n".join(lines) + "\n")
    code, log, _ = play(game, "patched", where, int(seconds + 1), where / "script.txt", configuration="Release", extra=["--load", "--ride", "--repeatable", "--size", size], saves=saves / game,
                        settings=("try_effects=on", "texture_pack=original", f"graphics={graphics}"))
    bad = [line for line in log.splitlines() if any(word in line.lower() for word in ("fatal", "no pipeline", "not possible", "no room", "no picture"))]
    return where / "shots", f"exit code {code}" if code else bad[0] if bad else ""


def picture(path):
    return Image.open(path).convert("RGB")


def share(difference, least=CLEARLY):
    counts = difference.convert("L").histogram()
    return 100 * sum(counts[least:]) / sum(counts)


def flicker(plain, changed):
    """The share of pixels that jump for one picture and come back, in what the effects add to the picture."""
    return max(jumps([ImageChops.subtract(picture(b), picture(a), 2, 128).convert("L") for a, b in zip(plain, changed)], CLEARLY // 2), default=0.0)


def own_flicker(film):
    """The same within one run: two rides are never at the same place in the same picture."""
    found = jumps([picture(path).convert("L") for path in film], CLEARLY)
    return sum(found) / max(len(found), 1)


def jumps(parts, least):
    found = []
    for first, middle, last in zip(parts, parts[1:], parts[2:]):
        jump = ImageChops.subtract(ImageChops.difference(first, middle), ImageChops.difference(first, last))
        found.append(share(jump, least))
    return found


def films_of(shots):
    pictures, at, result = sorted((shots / "film").glob("*.bmp")), 0, {}
    for name, (_, seconds, _) in sorted(FILMS.items(), key=lambda film: film[1][0]):
        count = round(seconds * 60)
        result[name] = pictures[at:at + count]
        at += count
    return result


def sheet(rows, path):
    image = Image.new("RGB", (SMALL[0] * max(len(row) for row in rows), SMALL[1] * len(rows)))
    for y, row in enumerate(rows):
        for x, (title, source) in enumerate(row):
            image.paste(picture(source).resize(SMALL), (x * SMALL[0], y * SMALL[1]))
            ImageDraw.Draw(image).text((x * SMALL[0] + 6, y * SMALL[1] + 6), title, fill="yellow")
    image.save(path, quality=88)


def same_everywhere(game, arguments, script, folder):
    """The largest share of pixels that differ clearly between Vulkan and DirectX 12, in the same script."""
    with ThreadPoolExecutor(2) as pool:
        one, two = pool.map(lambda way: run(game, arguments.saves, f"both-{way}", script, folder, way, arguments.size), ("vulkan", "directx12"))
    if one[1] or two[1]:
        return None, one[1] or two[1]
    return max(share(ImageChops.difference(picture(path), picture(two[0] / path.name))) for path in one[0].glob("*.png")), ""


def check(game, arguments, effects, folder):
    choices, everything = combinations(effects), tuple(effects)
    jobs = {"still": still_script(effects, choices), "plain": film_script(effects, ()), "changed": film_script(effects, everything), "places": place_script(game, effects)}
    with ThreadPoolExecutor(4) as pool:
        done = {name: pool.submit(run, game, arguments.saves, name, script, folder, arguments.graphics, arguments.size) for name, script in jobs.items()}
    both, trouble = same_everywhere(game, arguments, still_script(effects, choices), folder) if sys.platform == "win32" else (None, "")
    shots, problems = {}, [f"both: {trouble}"] if trouble else []
    for name, job in done.items():
        shots[name], problem = job.result()
        problems += [f"{name}: {problem}"] if problem else []
    if problems:
        return game, [], problems, [], []
    results = [(name, flicker(films_of(shots["plain"])[name], films_of(shots["changed"])[name])) for name in FILMS if name != "ride"]
    results += [(f"ride, {name}", own_flicker(films_of(shots[name])["ride"])) for name in ("plain", "changed")]
    for name in "plain", "changed":
        results.append((f"back, {name}", share(ImageChops.difference(picture(shots[name] / "before.png"), picture(shots[name] / "after.png")))))
    results += [("DirectX 12 against Vulkan", both)] if both is not None else []
    row = [("without", shots["still"] / f"{'+'.join(choices[-1])}-before.png"), *(("+".join(chosen), shots["still"] / f"{'+'.join(chosen)}.png") for chosen in choices)]
    tour = [(f"{place} {title}", shots["places"] / f"{place}{end}.png") for place in PLACES[game] for title, end in (("without", "-before"), ("with", ""))]
    return game, results, problems, row, tour


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("effects", nargs="+", help="name=level, such as light=3")
    parser.add_argument("--saves", type=Path, required=True)
    parser.add_argument("--games", nargs="+", default=GAMES, choices=GAMES)
    parser.add_argument("--graphics", default="vulkan")
    parser.add_argument("--size", default="1280x720")
    parser.add_argument("--folder", type=Path, default=ROOT / "build" / "effects")
    arguments = parser.parse_args()
    effects = dict(effect.split("=") for effect in arguments.effects)
    folder = arguments.folder / arguments.graphics
    rows, tours, failed = [], [], False
    with ThreadPoolExecutor(len(arguments.games)) as pool:
        for game, results, problems, row, tour in pool.map(lambda game: check(game, arguments, effects, folder), arguments.games):
            print(f"{game:7}", ", ".join(f"{name} {value:.3f} %" for name, value in results) or "; ".join(problems))
            failed |= bool(problems)
            rows += [row] if row else []
            tours += [tour[:4], tour[4:]] if tour else []
    if rows:
        sheet(rows, folder / "sheet.jpg")
        sheet(tours, folder / "places.jpg")
        print(folder / "sheet.jpg", folder / "places.jpg")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
