#include "tennis.h"
#include <stdio.h>
#include <string.h>

// ─── Internal Helpers ───────────────────────────────────────────────

static void save_snapshot(MatchState *state) {
  if (state->undo_count < UNDO_STACK_SIZE) {
    state->undo_stack[state->undo_count] = state->current;
    state->undo_count++;
  } else {
    // Shift stack left, drop oldest
    memmove(&state->undo_stack[0], &state->undo_stack[1],
            sizeof(ScoreSnapshot) * (UNDO_STACK_SIZE - 1));
    state->undo_stack[UNDO_STACK_SIZE - 1] = state->current;
  }
}

static void switch_server(MatchState *state) {
  state->current.serving_player = (state->current.serving_player + 1) % 2;
}

static bool check_set_won(MatchState *state, uint8_t player) {
  uint8_t set = state->current.current_set;
  uint8_t p_games = state->current.games[set][player];
  uint8_t o_games = state->current.games[set][1 - player];

  // Won tiebreak -> won set
  if (state->current.is_tiebreak) {
    return false; // Tiebreak win is handled in add_tiebreak_point
  }

  // Standard set: 6 games with 2-game lead
  if (p_games >= 6 && (p_games - o_games) >= 2) {
    return true;
  }

  return false;
}

static bool check_match_won(MatchState *state, uint8_t player) {
  uint8_t sets_needed = (state->config.best_of_sets / 2) + 1;
  return state->current.sets[player] >= sets_needed;
}

static void win_game(MatchState *state, uint8_t player) {
  uint8_t set = state->current.current_set;
  state->current.games[set][player]++;
  state->current.points[0] = 0;
  state->current.points[1] = 0;
  switch_server(state);

  // Check for tiebreak (6-6)
  if (state->current.games[set][0] == 6 && state->current.games[set][1] == 6) {
    state->current.is_tiebreak = true;
    state->current.tiebreak_points[0] = 0;
    state->current.tiebreak_points[1] = 0;
    return;
  }

  // Check if set is won
  if (check_set_won(state, player)) {
    state->current.sets[player]++;
    state->current.current_set++;

    // Check if match is won
    if (check_match_won(state, player)) {
      state->match_over = true;
      state->winner = player;
    }
  }
}

static void win_tiebreak(MatchState *state, uint8_t player) {
  uint8_t set = state->current.current_set;
  state->current.games[set][player]++; // Will become 7
  state->current.is_tiebreak = false;
  state->current.tiebreak_points[0] = 0;
  state->current.tiebreak_points[1] = 0;
  state->current.points[0] = 0;
  state->current.points[1] = 0;

  state->current.sets[player]++;
  state->current.current_set++;
  switch_server(state);

  if (check_match_won(state, player)) {
    state->match_over = true;
    state->winner = player;
  }
}

// ─── Public API ─────────────────────────────────────────────────────

void tennis_init_match(MatchState *state, MatchConfig config) {
  memset(state, 0, sizeof(MatchState));
  state->config = config;
  state->current.serving_player = 0;
  state->match_over = false;
  state->ended_early = false;
  state->undo_count = 0;
}

bool tennis_add_point(MatchState *state, uint8_t player) {
  if (state->match_over)
    return true;

  save_snapshot(state);

  // ── Tiebreak scoring ──
  if (state->current.is_tiebreak) {
    state->current.tiebreak_points[player]++;
    uint8_t p = state->current.tiebreak_points[player];
    uint8_t o = state->current.tiebreak_points[1 - player];

    // Switch serve every 2 points in tiebreak (after first point, then every 2)
    uint8_t total = p + o;
    if (total == 1 || (total > 1 && (total - 1) % 2 == 0)) {
      switch_server(state);
    }

    // Win tiebreak: at least 7 points, 2 ahead
    if (p >= 7 && (p - o) >= 2) {
      win_tiebreak(state, player);
    }

    return state->match_over;
  }

  // ── Regular game scoring ──
  uint8_t *pp = &state->current.points[player];
  uint8_t *po = &state->current.points[1 - player];

  if (*pp < 3) {
    // 0->1(15), 1->2(30), 2->3(40)
    (*pp)++;
  } else if (*pp == 3 && *po < 3) {
    // Player at 40, opponent below 40 -> win game
    win_game(state, player);
  } else if (*pp == 3 && *po == 3) {
    // Deuce -> Advantage
    *pp = 4; // AD
  } else if (*pp == 4) {
    // Player has advantage -> wins game
    win_game(state, player);
  } else if (*po == 4) {
    // Opponent had advantage -> back to deuce
    *po = 3;
  }

  return state->match_over;
}

bool tennis_undo_point(MatchState *state) {
  if (state->undo_count <= 0)
    return false;

  state->undo_count--;
  state->current = state->undo_stack[state->undo_count];
  state->match_over = false;
  state->ended_early = false;
  return true;
}

void tennis_end_match_early(MatchState *state) {
  if (state->match_over)
    return;

  state->match_over = true;
  state->ended_early = true;

  // Determine winner by sets, then games (in current set), then points
  if (state->current.sets[0] > state->current.sets[1]) {
    state->winner = 0;
  } else if (state->current.sets[1] > state->current.sets[0]) {
    state->winner = 1;
  } else {
    uint8_t set = state->current.current_set;
    if (state->current.games[set][0] > state->current.games[set][1]) {
      state->winner = 0;
    } else if (state->current.games[set][1] > state->current.games[set][0]) {
      state->winner = 1;
    } else {
      // Tie in games too — check points
      if (state->current.points[0] >= state->current.points[1]) {
        state->winner = 0;
      } else {
        state->winner = 1;
      }
    }
  }
}

bool tennis_is_match_over(const MatchState *state) { return state->match_over; }

const char *tennis_get_point_string(const MatchState *state, uint8_t player) {
  if (state->current.is_tiebreak) {
    static char tb_buf[2][4];
    snprintf(tb_buf[player], sizeof(tb_buf[player]), "%d",
             state->current.tiebreak_points[player]);
    return tb_buf[player];
  }

  switch (state->current.points[player]) {
  case 0:
    return "0";
  case 1:
    return "15";
  case 2:
    return "30";
  case 3:
    return "40";
  case 4:
    return "AD";
  default:
    return "?";
  }
}

void tennis_get_point_display(const MatchState *state, char *buf,
                              size_t buf_size) {
  if (state->current.is_tiebreak) {
    snprintf(buf, buf_size, "%d - %d", state->current.tiebreak_points[0],
             state->current.tiebreak_points[1]);
    return;
  }

  uint8_t p0 = state->current.points[0];
  uint8_t p1 = state->current.points[1];

  if (p0 == 3 && p1 == 3) {
    snprintf(buf, buf_size, "DEUCE");
  } else if (p0 == 4) {
    snprintf(buf, buf_size, "AD - 40");
  } else if (p1 == 4) {
    snprintf(buf, buf_size, "40 - AD");
  } else {
    snprintf(buf, buf_size, "%s - %s", tennis_get_point_string(state, 0),
             tennis_get_point_string(state, 1));
  }
}

void tennis_get_games_display(const MatchState *state, char *buf,
                              size_t buf_size) {
  uint8_t set = state->current.current_set;
  if (set >= MAX_SETS)
    set = MAX_SETS - 1;
  snprintf(buf, buf_size, "%d - %d", state->current.games[set][0],
           state->current.games[set][1]);
}

void tennis_get_sets_display(const MatchState *state, char *buf,
                             size_t buf_size) {
  snprintf(buf, buf_size, "%d - %d", state->current.sets[0],
           state->current.sets[1]);
}

void tennis_get_set_details(const MatchState *state, char *buf,
                            size_t buf_size) {
  buf[0] = '\0';
  uint8_t total_sets = state->current.current_set;
  if (state->match_over && !state->ended_early) {
    // Include the final set
  }
  // Show all played sets
  uint8_t sets_to_show = total_sets;
  if (state->match_over) {
    sets_to_show = total_sets; // current_set was incremented
  }

  for (uint8_t i = 0; i < sets_to_show && i < MAX_SETS; i++) {
    char set_buf[16];
    snprintf(set_buf, sizeof(set_buf), "%d-%d", state->current.games[i][0],
             state->current.games[i][1]);
    if (i > 0) {
      strncat(buf, "  ", buf_size - strlen(buf) - 1);
    }
    strncat(buf, set_buf, buf_size - strlen(buf) - 1);
  }
}

uint8_t tennis_get_serving_player(const MatchState *state) {
  return state->current.serving_player;
}

void tennis_get_player_games_per_set(const MatchState *state, uint8_t player,
                                     char *buf, size_t buf_size) {
  int pos = 0;
  uint8_t total = state->config.best_of_sets;
  for (uint8_t s = 0; s < total && s < MAX_SETS; s++) {
    if (s > 0 && pos < (int)buf_size - 2) {
      buf[pos++] = ' ';
      buf[pos++] = ' ';
    }
    if (pos < (int)buf_size - 1) {
      pos += snprintf(buf + pos, buf_size - pos, "%d",
                      state->current.games[s][player]);
    }
  }
  if (pos < (int)buf_size) {
    buf[pos] = '\0';
  }
}
