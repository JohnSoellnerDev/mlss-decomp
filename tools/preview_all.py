#!/usr/bin/env python3
"""Writes every song, sprite and map of the game as files that any program opens, with your changes in data/.

    python3 tools/preview_all.py previews/                               everything
    python3 tools/preview_all.py previews/ --only songs,maps             only some of it: songs, sprites, maps
    python3 tools/preview_all.py previews/ --no-gif --sprite-scale 4     without one kind of file, or larger

  songs/music/, songs/sfx/      NAME.wav to listen to and NAME.mid with the notes         --no-wav, --no-midi
  sprites/BANK/                 NUMBER_NAME.png with all frames, NUMBER_NAME.gif in motion  --no-sheets, --no-gif
  maps/                         room_NUMBER_PLACE.png
  maps_overlays/                the same with the collision, objects, zones and blocks    --no-overlays
  README.txt                    what is there, and what was left out

Needs baserom.gba and data/ (configure.py). Files of the same name are replaced, nothing is deleted. What the pictures and
sounds show is explained in tools/songs.py, tools/preview_sprite.py and tools/render_map.py, which do the work."""
import argparse
import functools
import glob
import os
import re
import sys
import time
import unicodedata
from collections import Counter, namedtuple
from concurrent.futures import ProcessPoolExecutor, as_completed

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import maps  # noqa: E402
import preview_sprite  # noqa: E402
import render_map  # noqa: E402
import songs  # noqa: E402

KINDS = "songs", "sprites", "maps"
# The banks of gSpriteTables: the folder of each, and what it has
BANKS = [
    ("00_field_bros", "Mario and Luigi on the map, with their hammers, hands and splashes"),
    ("01_battle_bros", "Mario and Luigi in battles, and the effects and words of their attacks"),
    ("02_field_characters", "the people and bosses on the map and in cutscenes"),
    ("03_battle_enemies", "enemies and bosses in battles, with their shots and effects"),
    ("04_minigames", "the minigames"),
    ("05_pause_and_save_menus", "the pause menu and the save menu"),
    ("06_battle_hud", "icons, results, level ups and shadows of the battles"),
    ("07_field_objects", "blocks, items, signs, scenery and icons of the map"),
    ("08_field_enemies", "the enemies that walk about on the map"),
    ("09_title_and_credits", "the title screen and the credits"),
    ("10_cutscene_sparkle", "a blue sparkle"),
]
SONG_FOLDERS = {"gMusic": "songs/music", "gSfx": "songs/sfx"}
SONGS = os.path.join(maps.ROOT, "data/sound/songs/*.song.txt")
MAX_SECS = 120                      # the longest that a song may get
CHUNK = 4                           # sprites or rooms that a process takes at once: neighbors share tiles
UPDATES = 10                        # lines about the progress for each kind

Job = namedtuple("Job", "kind item name")        # what is made: the path of a song, (bank, number), or the number of a room
Result = namedtuple("Result", "job files skipped error")  # files: (folder, ending, bytes)


# ---- what each process does

@functools.cache
def tones():
    return songs.Bank(os.path.join(maps.ROOT, "data/sound/samples"))


@functools.cache
def rooms():
    return maps.Maps()


def slug(text):
    """Only a-z, 0-9 and _: Joke's End -> jokes_end."""
    plain = unicodedata.normalize("NFKD", text).encode("ascii", "ignore").decode().lower().replace("'", "")
    return re.sub(r"[^a-z0-9]+", "_", plain).strip("_")


def make_song(job, args):
    """(the files as (folder, name), why there are none)"""
    score, folder = songs.Score(job.item), SONG_FOLDERS[re.match(r"g[A-Z][a-z]+", job.name)[0]]
    if not score.used:
        return [], "has no tracks"
    out = []
    if args.wav:
        out.append((folder, job.name + ".wav"))
        songs.write_wav(os.path.join(args.out, *out[-1]), songs.to_wav(score, tones(), MAX_SECS))
    if args.midi:
        out.append((folder, job.name + ".mid"))
        preview_sprite.save(os.path.join(args.out, *out[-1]), songs.to_midi(score, MAX_SECS, job.name))
    return out, None


def make_sprite(job, args):
    bank, number = job.item
    sprite, folder = preview_sprite.game().sprite(bank, number, False), f"sprites/{BANKS[bank][0]}"
    files = [(folder, f"{number:03}_{sprite.name}{ending}") for ending in (".png", ".gif")]
    sheet, gif = (os.path.join(args.out, *file) if wanted else None for file, wanted in zip(files, (args.sheets, args.gif)))
    drawn, text = preview_sprite.draw(sprite, None, args.sprite_scale, sheet, gif)
    preview_sprite.Sprite.picture.cache_clear()  # or every sprite would stay in memory
    return ([file for file, path in zip(files, (sheet, gif)) if path], None) if drawn else ([], text.partition(": ")[2])


def make_map(job, args):
    room = rooms().room(job.item)
    name = f"room_{job.item:03}_{'unnamed' if room.title == maps.NO_NAME else slug(room.title) or 'unnamed'}.png"
    rows, out = render_map.draw_layers(room), []
    for folder, overlays in (("maps", ()), ("maps_overlays", render_map.OVERLAYS))[:1 + args.overlays]:
        out.append((folder, name))
        preview_sprite.save(os.path.join(args.out, folder, name), render_map.paint(room, rows, overlays, args.map_scale))
    maps.Room.metatile.cache_clear()
    return out, None


MAKERS = {"songs": make_song, "sprites": make_sprite, "maps": make_map}


def make(jobs, args):
    """Does some jobs. One that fails does not stop the others: the files in data/ may have mistakes in them."""
    results = []
    for job in jobs:
        try:
            files, skipped = MAKERS[job.kind](job, args)
            sized = [(folder, os.path.splitext(name)[1], os.path.getsize(os.path.join(args.out, folder, name))) for folder, name in files]
            results.append(Result(job, sized, skipped, None))
        except (Exception, SystemExit) as e:  # the other tools end with sys.exit when a file is missing
            results.append(Result(job, [], None, f"{type(e).__name__}: {e}"))
    return results


# ---- what there is to do

def jobs_of(kind):
    if kind == "songs":
        return [Job(kind, path, songs.title_of(path)) for path in sorted(glob.glob(SONGS))]
    if kind == "maps":
        return [Job(kind, number, f"room {number}") for number in range(len(rooms().areas))]
    game = preview_sprite.game()
    if len(game.tables.banks) != len(BANKS):
        sys.exit(f"gSpriteTables has {len(game.tables.banks)} banks, BANKS in {__file__} has {len(BANKS)}")
    return [Job(kind, (bank, number), f"{BANKS[bank][0]}/{number:03}_{game.name(entry.cells)}")
            for bank, entries in enumerate(game.tables.banks) for number, entry in enumerate(entries)]


def chunks_of(jobs):
    """The long ones first, so that the processes end together: songs one by one, the music (most commands) before the sounds."""
    first = sorted((job for job in jobs if job.kind == "songs"), key=lambda job: -os.path.getsize(job.item))
    rest = [job for job in jobs if job.kind != "songs"]
    return [[job] for job in first] + [rest[i:i + CHUNK] for i in range(0, len(rest), CHUNK)]


def folders_of(kinds, args):
    found = {"songs": [*SONG_FOLDERS.values()], "sprites": [f"sprites/{folder}" for folder, _ in BANKS],
             "maps": ["maps"] + ["maps_overlays"] * args.overlays}
    return [folder for kind in kinds for folder in found[kind]]


def run(jobs, args):
    """The results of all jobs, with a line now and then."""
    results, done, totals = [], Counter(), Counter(job.kind for job in jobs)
    with ProcessPoolExecutor(args.jobs) as pool:
        for future in as_completed([pool.submit(make, chunk, args) for chunk in chunks_of(jobs)]):
            for result in future.result():
                results.append(result)
                kind = result.job.kind
                done[kind] += 1
                if done[kind] * UPDATES // totals[kind] > (done[kind] - 1) * UPDATES // totals[kind]:
                    print(f"{kind:8}{done[kind]:5} of {totals[kind]}", flush=True)
    return sorted(results, key=lambda result: result.job)


# ---- what came out

def size_text(size):
    return f"{size / 1e6:,.1f} MB"


def table(results, folders):
    """A line for each folder: its files by ending and their size."""
    counts, sizes = Counter(), Counter()
    for folder, ending, size in (file for result in results for file in result.files):
        counts[folder, ending] += 1
        sizes[folder] += size
    lines = []
    for folder in folders:
        text = ", ".join(f"{count} {ending}" for (place, ending), count in sorted(counts.items()) if place == folder)
        lines.append(f"{folder + '/':34}{text or 'nothing':24}{size_text(sizes[folder]):>12}")
    return lines + [f"{'total':34}{f'{sum(counts.values())} files':24}{size_text(sum(sizes.values())):>12}"]


def notes(results):
    """What was left out and what failed."""
    skipped = [f"  {r.job.name}: {r.skipped}" for r in results if r.skipped]
    failed = [f"  {r.job.name}: {r.error}" for r in results if r.error]
    return [f"Skipped: {len(skipped)}", *skipped, *([f"Failed: {len(failed)}", *failed] if failed else [])]


def readme(results, kinds, folders, args):
    off = [f"--no-{name}" for name in ("wav", "midi", "gif", "sheets", "overlays") if not getattr(args, name)]
    about = {"songs": [f"songs/           music/ and sfx/: .wav is the sound, until every track has jumped back once",
                       f"                 (at most {MAX_SECS} s), .mid the notes. The names say where a song is heard."],
             "sprites": ["sprites/         a folder for each bank of gSpriteTables, files by their number in it. .png has all frames,",
                         "                 an animation in one or more rows; .gif plays the animations one after the other:",
                         *(f"                 {folder + '/':26}{text}" for folder, text in BANKS)],
             "maps": ["maps/            the rooms by their number and place, as they are at first",
                      *["maps_overlays/   the same with what is in them: the height of the floor from blue (low) to red,",
                        "                 characters green, enemies red, other objects yellow, zones that start a script cyan,",
                        "                 blocks orange, places with beans white"] * args.overlays]}
    return "\n".join([
        "Songs, sprites and maps of the game, written by tools/preview_all.py from baserom.gba and data/.",
        "They belong to the game: do not publish them.", "",
        *(line for kind in kinds for line in about[kind]), "",
        f"Options: --only {','.join(kinds)} --sprite-scale {args.sprite_scale} --map-scale {args.map_scale} {' '.join(off)}".rstrip(), "",
        *table(results, folders), "", *notes(results), ""])


def kinds_from(text):
    kinds = [name.strip() for name in text.split(",") if name.strip()]
    if not kinds or not set(kinds) <= set(KINDS):
        raise argparse.ArgumentTypeError(f"one or more of {','.join(KINDS)}")
    return [kind for kind in KINDS if kind in kinds]


def positive(text):
    number = int(text)
    if number < 1:
        raise argparse.ArgumentTypeError("it is 1 or more")
    return number


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("out", metavar="FOLDER")
    parser.add_argument("--only", type=kinds_from, default=list(KINDS), metavar="KINDS", help="some of songs,sprites,maps")
    for name, text in (("wav", "the songs as sound"), ("midi", "the songs as MIDI"), ("gif", "the sprites in motion"),
                       ("sheets", "the sprites as pictures"), ("overlays", "the maps with what is in them")):
        parser.add_argument(f"--no-{name}", dest=name, action="store_false", help=f"without {text}")
    parser.add_argument("--sprite-scale", type=positive, default=2, metavar="N", help="makes each pixel N times as large (2)")
    parser.add_argument("--map-scale", type=positive, default=1, metavar="N", help="the same for the maps (1)")
    parser.add_argument("--jobs", type=positive, default=int(os.environ.get("PC_CPUS") or os.cpu_count() or 1), metavar="N",
                        help="how many processes work at once (PC_CPUS, or one for each core)")
    args = parser.parse_args()
    kinds = [kind for kind in args.only if kind == "maps" or (args.wav or args.midi if kind == "songs" else args.sheets or args.gif)]
    if not kinds:
        parser.error("these options leave nothing to write")

    start, folders = time.monotonic(), folders_of(kinds, args)
    rooms()                         # says so if baserom.gba or data/ is missing
    jobs = [job for kind in kinds for job in jobs_of(kind)]
    for folder in folders:
        os.makedirs(os.path.join(args.out, folder), exist_ok=True)
    results = run(jobs, args)
    with open(os.path.join(args.out, "README.txt"), "w", encoding="utf-8") as f:
        f.write(readme(results, kinds, folders, args))
    print("\n".join(["", *table(results, folders), "", *notes(results), "", f"{args.out}: done in {time.monotonic() - start:.1f} s"]))
    if any(result.error for result in results):
        sys.exit(1)


if __name__ == "__main__":
    main()
