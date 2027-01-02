"""A long file of scripts or texts in data/ as many short ones: the file itself is then a list of them in ROM order,

    # comment
    include field/stardust_fields.field.script

with paths from the folder the list is in. tools/scripts.py and tools/texts.py read both, a list like one long file.
Here is also how the files are divided: by place, enemy or battle, as the names of the scripts say. What follows one another in
the ROM stays together, so a place that comes up again further on gets another file, `stardust_fields_2`."""
import os
import re

INCLUDE = "include "

# The places with more than one script, and how the names of their scripts begin if it is not the same
PLACES = ["BeanbeanAirport", "BeanbeanCastleTown", "BeanbeanCastle", "BowsersCastle", "ChateauDeChucklehuck", "ChucklehuckWoods",
          "GuffawhaRuins", "GwarharLagoon", "HoohooMountain", "HoohooVillage", "JokesEnd", "KoopaCruiser", "LittleFungitown",
          "OhoOasis", "OhoOceanSeabed", "OhoOcean", "RepairedKoopaCruiser", "SsChuckola", "StardustFields", "SurfingGameIsland",
          "TeeheeValley", "ToadtownSquare", "WoohooHooniversity", "YoshiTheater"]
OTHER_NAMES = {r"(Nw|Ne|Sw|Se|North|South|East|West)Beanbean": "beanbean_fields", r"Seabed": "oho_ocean_seabed",
               r"(Field|Common|ItemFound|BeanFound|Room|RoomDefault)Scripts?\d*$": "common"}
SHORT = 12  # messages: fewer that follow one another do not get a file of their own


def included(path):
    """The files that a list takes in, in order; of any other file just this one."""
    found = []
    with open(path, encoding="utf-8") as f:
        for number, line in enumerate(f, 1):
            line = line.split("#")[0].strip()
            if line.startswith(INCLUDE):
                found.append(os.path.join(os.path.dirname(path), line[len(INCLUDE):].strip()))
            elif line and not found:
                return [path]
            elif line:
                raise SystemExit(f"{path}:{number}: {line}: a list of files has nothing but includes")
    return found or [path]


def snake_case(name):
    """StardustFields -> stardust_fields, HermieIII -> hermie_iii"""
    return re.sub(r"(?<=[a-z])(?=[A-Z0-9])|(?<=[0-9])(?=[A-Z])", "_", name).lower()


def place_of(script):
    """The file for a script of the field: gBowsersCastleScript3 -> bowsers_castle."""
    name = script[1:]
    for start, place in OTHER_NAMES.items():
        if re.match(start, name):
            return place
    return snake_case(next((p for p in PLACES if name.startswith(p)), re.sub(r"Scripts?\d*$", "", name)))


def fighter_of(script):
    """The file for a script of the battle: gGoombaTurnScript2 -> goomba; the scripts of battles stay together."""
    battle = re.fullmatch(r"g(Battle\d+)Script", script)
    if battle:
        return "battles"
    if re.match(r"g(CommonBattleScripts|NoTurn|DefaultTurn)", script):
        return "common"
    return snake_case(re.fullmatch(r"g(\w+?)TurnScript(\d*|Parts)", script)[1])


def numbered(names):
    """The same names, those that came up before with _2, _3 ... behind them."""
    counts = {}
    for name in names:
        counts[name] = counts.get(name, 0) + 1
        yield f"{name}_{counts[name]}" if counts[name] > 1 else name


def divide(scripts, file_of):
    """Scripts that follow one another as [(file, [script])]."""
    runs = []
    for script in scripts:
        file = file_of(script)
        if runs and runs[-1][0] == file:
            runs[-1][1].append(script)
        else:
            runs.append((file, [script]))
    files = [snake_case(own[0][1:].removesuffix("Script")) if file == "battles" and len(own) == 1 else file for file, own in runs]
    return list(zip(numbered(files), [own for _, own in runs]))


def smooth(places, least=SHORT):
    """Places of messages that follow one another as [place, first, end]. None is a message that no script shows; short runs
    go to the longer one of their neighbors."""
    runs = []
    for i, place in enumerate(places):
        if runs and place in (None, runs[-1][0]):
            runs[-1][2] = i + 1
        elif runs and runs[-1][0] is None:
            runs[-1][0], runs[-1][2] = place, i + 1
        else:
            runs.append([place, i, i + 1])
    length = lambda run: run[2] - run[1]
    while len(runs) > 1 and length(min(runs, key=length)) < least:
        i = runs.index(min(runs, key=length))
        near = [j for j in (i - 1, i + 1) if 0 <= j < len(runs)]
        other = runs[max(near, key=lambda j: length(runs[j]))]
        other[1], other[2] = min(other[1], runs[i][1]), max(other[2], runs[i][2])
        del runs[i]
        merged = []
        for run in runs:
            if merged and merged[-1][0] == run[0]:
                merged[-1][2] = run[2]
            else:
                merged.append(run)
        runs = merged
    return runs
