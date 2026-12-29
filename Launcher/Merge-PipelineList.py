"""Adds the shader recipes in <folder>/pipeline_cache.db that the shipped list lacks (Grow-PipelineList.ps1, doc 55).

    python Launcher/Merge-PipelineList.py <folder> runtime/assets/pipeline/initial_pipeline_cache.db

A game's own cache holds many recipes twice, differing only in bits aurora sets from the player's settings at each warm-up
(gx.cpp apply_per_pixel_lighting: ShaderConfig's third byte, bits 3-6). Those build the same shader, so they are left out.
"""
import pathlib
import shutil
import sqlite3
import sys
import tempfile

GX = 1  # aurora's ShaderType
SETTINGS_BYTE, SETTINGS_BITS = 10, 0x78  # PipelineConfig: version (4), then up to shaderConfig (8), + 2

COLUMNS = "type, hash, config_version, config_size, config, first_frame_used"


def rows(db):
    with tempfile.TemporaryDirectory() as folder:  # (a copy: the -wal file beside it is read too)
        for part in db.parent.glob(db.name + "*"):
            shutil.copy(part, folder)
        connection = sqlite3.connect(pathlib.Path(folder) / db.name)
        found = connection.execute(f"SELECT {COLUMNS} FROM pipeline_cache").fetchall()
        connection.close()
        return found


def key(row):
    config = bytearray(row[4])
    if row[0] == GX:
        config[SETTINGS_BYTE] &= ~SETTINGS_BITS & 0xFF
    return row[0], bytes(config)


def main():
    source, shipped = pathlib.Path(sys.argv[1]) / "pipeline_cache.db", pathlib.Path(sys.argv[2])
    old = rows(shipped)
    versions = {(r[0], r[2], r[3]) for r in old if r[0] == GX}
    have, new = {key(r) for r in old}, []
    for row in sorted(rows(source), key=lambda r: (r[5], r[1])):
        if row[0] == GX and (row[0], row[2], row[3]) not in versions:
            sys.exit(f"{source}: another recipe version than the shipped list's: build and collect again")
        if key(row) not in have:
            have.add(key(row))
            new.append(row)
    if new:
        connection = sqlite3.connect(shipped)
        connection.executemany(f"INSERT OR IGNORE INTO pipeline_cache ({COLUMNS}) VALUES (?, ?, ?, ?, ?, ?)", new)
        connection.commit()
        connection.execute("VACUUM")
        connection.close()
    print(f"{shipped.name}: {len(old)} recipes, {len(new)} added")


main()
