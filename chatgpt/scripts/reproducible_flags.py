# reproducible_flags.py — normalise build-tree paths in debug info and __FILE__.
#
# P12 of docs/esp32-p4-repos-analise.md: -ffile-prefix-map replaces the build
# tree prefix, so a binary does not carry /home/<user>/... and two trees can be
# compared. It is a prerequisite, not the whole job: the firmware still embeds
# __DATE__/__TIME__ (FIRMWARE_BUILD_DATETIME, shown in the UI and file headers),
# so bit-identical builds need a pinned SOURCE_DATE_EPOCH plus a two-build
# verification (documented in the analysis, not done here).
import os

Import("env")  # noqa: F821 — SCons builtin, only defined under `pio run`

_project = env.subst("$PROJECT_DIR").replace("\\", "/")
_repo = os.path.normpath(os.path.join(_project, "..")).replace("\\", "/")

env.Append(BUILD_FLAGS=[
    "-ffile-prefix-map=%s=/node32-hub/chatgpt" % _project,
    "-ffile-prefix-map=%s=/node32-hub" % _repo,
])
print("[repro] file-prefix-map: %s -> /node32-hub/chatgpt" % _project)
