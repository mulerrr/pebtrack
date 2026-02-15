#pragma once

#include <pebble.h>

// Maximum number of sets in a match
#define MAX_SETS 5

// Maximum undo history
#define UNDO_STACK_SIZE 50

// Tennis point values for display
typedef enum {
  POINT_0 = 0,
  POINT_15 = 1,
  POINT_30 = 2,
  POINT_40 = 3,
  POINT_AD = 4 // Advantage
} TennisPoint;

// Match configuration
typedef struct {
  uint8_t best_of_sets; // 1 or 3
  bool no_ad_scoring;   // Sudden death at deuce (future use)
} MatchConfig;

// Score snapshot for undo
typedef struct {
  uint8_t points[2];          // Current point count (raw: 0,1,2,3,4+)
  uint8_t games[MAX_SETS][2]; // Games per set per player
  uint8_t sets[2];            // Sets won per player
  uint8_t current_set;        // Current set index (0-based)
  bool is_tiebreak;           // Currently in a tiebreak?
  uint8_t tiebreak_points[2]; // Tiebreak point count
  uint8_t serving_player;     // 0 or 1
} ScoreSnapshot;

// Full match state
typedef struct {
  MatchConfig config;
  ScoreSnapshot current;
  ScoreSnapshot undo_stack[UNDO_STACK_SIZE];
  int undo_count;
  bool match_over;
  uint8_t winner;   // 0 or 1 (valid only if match_over)
  bool ended_early; // True if ended via long-press
} MatchState;

// Initialize a new match
void tennis_init_match(MatchState *state, MatchConfig config);

// Add a point to a player (0 or 1). Returns true if match ended.
bool tennis_add_point(MatchState *state, uint8_t player);

// Undo the last point. Returns true if undo was successful.
bool tennis_undo_point(MatchState *state);

// End match early
void tennis_end_match_early(MatchState *state);

// Check if match is over
bool tennis_is_match_over(const MatchState *state);

// Get point display string (e.g., "0", "15", "30", "40", "AD")
const char *tennis_get_point_string(const MatchState *state, uint8_t player);

// Get the score line for display (e.g., "40 - 30" or "DEUCE" or "AD - 40")
void tennis_get_point_display(const MatchState *state, char *buf,
                              size_t buf_size);

// Get games display for current set (e.g., "4 - 3")
void tennis_get_games_display(const MatchState *state, char *buf,
                              size_t buf_size);

// Get sets display (e.g., "1 - 0")
void tennis_get_sets_display(const MatchState *state, char *buf,
                             size_t buf_size);

// Get set detail for match summary (e.g., "6-4  3-6  7-5")
void tennis_get_set_details(const MatchState *state, char *buf,
                            size_t buf_size);

// Get serving player (0 or 1)
uint8_t tennis_get_serving_player(const MatchState *state);

// Get per-set games for a player (e.g., "2 0 0" for best-of-3)
void tennis_get_player_games_per_set(const MatchState *state, uint8_t player,
                                     char *buf, size_t buf_size);
