// Local multiplayer controllers.
//
// The input library starts in single-player mode, where every controller and
// the keyboard drive player 1 together. In that mode it also sends the same
// input to the other N64 ports, so in a 2-player game both controllers moved
// both riders. When the game starts its 2-player mode (Match Race VS, the
// HEAD2HEAD flow mode), this asks the input library for a 2-player game: it
// shows "Assign Controllers", where each player presses a button on their own
// controller (or a key, for the keyboard), and from then on each N64 port reads
// only its own player's device. Any other mode goes back to single player.
//
// The hook is on GameFlow_startMode (bootup.uso 0x10FEC, recomp/us.toml), which
// the title menu calls with the flow mode in $a1: 0 N64DEMO, 1 TITLEDEMO,
// 2 HEAD2HEAD, 3 match race, 4 time attack, 5 trick attack, 6 training.

#include <atomic>
#include <cstdint>
#include <cstdio>

#include "game_config.h"
#include "recomp.h"
#include "recompinput/players.h"

namespace {
constexpr int32_t flow_head_to_head = 2;
std::atomic<int> requested_players{ 1 };
}

extern "C" void game_flow_start_mode(recomp_context* ctx) {
    const int32_t mode = int32_t(ctx->r5);
    const int players = mode == flow_head_to_head ? 2 : 1;
    if (requested_players.exchange(players) != players) {
        fprintf(stderr, "[multiplayer] flow mode %d: %d player%s\n", int(mode), players, players == 1 ? "" : "s");
        recompinput::players::request_game_player_count(size_t(players));
    }
}

namespace game {
void init_multiplayer() {
    // 1080 has at most two players.
    recompinput::players::set_player_count_range(1, 2);
}
}
