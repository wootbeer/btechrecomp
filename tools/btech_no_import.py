"""Android content-import hook for BattleTech Recomp.

The Android app calls run(argv) from the Mods import worker. This game has
no mod or content import, so it reports that and does nothing.
"""


def run(argv):
    return "BattleTech Recomp has no content to import."
