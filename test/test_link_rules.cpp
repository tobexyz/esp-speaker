#include "check.h"
#include "link_rules.h"

TEST(a_connection_that_was_quiet_longer_than_the_clock_interval_times_two_is_stale) {
    CHECK(!spk::connectionIsStale(0));
    CHECK(!spk::connectionIsStale(3000));   // the clock of the server answers every 3 s
    CHECK(!spk::connectionIsStale(spk::kStaleAfterMs));
    CHECK(spk::connectionIsStale(spk::kStaleAfterMs + 1));
    CHECK(spk::connectionIsStale(60000));
}

TEST(the_limit_is_above_two_clock_intervals_and_below_the_idle_limit_of_the_session) {
    CHECK(spk::kStaleAfterMs > 2 * 3000);   // one lost answer is no reason to give the connection up
    CHECK(spk::kStaleAfterMs < 20000);      // the session itself gives up after 20 s
}

TEST(a_new_connection_replaces_a_stale_one) {
    CHECK(!spk::newConnectionTakesOver(true, 1000, true, true));
    CHECK(spk::newConnectionTakesOver(true, 9000, true, true));
    CHECK(spk::newConnectionTakesOver(true, 9000, false, false));  // silent and not even active: gone
    CHECK(!spk::newConnectionTakesOver(false, 9000, true, false));  // nobody is waiting
}

TEST(a_new_connection_replaces_an_active_one_that_asks_for_no_playback) {
    // the phone keeps a connection open to show the state of the speaker (activation without "playback"): a server that wants to play takes the place
    CHECK(spk::newConnectionTakesOver(true, 100, true, false));
    CHECK(!spk::newConnectionTakesOver(true, 100, true, true));    // a server that plays is not thrown out by a second one
    CHECK(!spk::newConnectionTakesOver(true, 100, false, false));  // still in the handshake: it gets its chance
    CHECK(!spk::newConnectionTakesOver(false, 100, true, false));
}
