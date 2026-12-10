/* Add to Steam (src/steam_shortcut.cpp). */
#ifndef BTECH_STEAM_H
#define BTECH_STEAM_H
#include <stddef.h>

#ifdef __cplusplus
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace btech_steam {
    // Steam's folder and its accounts on this computer (userdata/<id>).
    struct Location {
        std::filesystem::path root;
        std::vector<std::string> accounts;
    };
    std::optional<Location> locate();
    // Started from Steam: it's in the library already.
    bool started_from_steam();
    bool steam_running();
    bool in_game_mode();   // Steam Deck Game Mode (gamescope)
    // Asks Steam to exit (steam://exit) and waits up to `seconds` for it.
    bool close_steam_and_wait(int seconds);
    // Starts Steam at its library (steam://open/games).
    void open_steam();
    struct Result {
        bool ok = false;
        bool added = false; // false: it was there already and has been updated
        int accounts = 0;
        int art = 0;        // artwork pictures saved
        std::string error;
    };
    // Adds this copy of the game to each account's shortcuts.vdf, or updates
    // its entry (the old file is kept as shortcuts.vdf.btech-backup), and
    // saves its artwork. Steam must be closed.
    Result add_shortcut(const Location& where);
}
extern "C" {
#endif

enum { BTECH_STEAM_IDLE, BTECH_STEAM_WORKING, BTECH_STEAM_DONE };
/* Starts adding the game to Steam in the background: closes Steam if it is
 * running (and starts it again afterwards). Returns 0 if already working. */
int btech_steam_start(void);
/* Where it is, with a message for the player. */
int btech_steam_status(char *message, size_t size);
/* The same, waiting until it is done (for --add-to-steam). Returns 1 on success. */
int btech_steam_add_now(char *message, size_t size);

#ifdef __cplusplus
}
#endif
#endif
