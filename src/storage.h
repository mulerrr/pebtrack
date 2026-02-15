#pragma once

#include "tennis.h"

// Persistent storage keys
// Key 0 = has-saved flag
// Keys 10+ = match data chunks (256 bytes each)
#define STORAGE_KEY_HAS_SAVED 0
#define STORAGE_KEY_MATCH_DATA_BASE 10

// Save match state to persistent storage
void storage_save_match(const MatchState *state);

// Load match state from persistent storage. Returns true if loaded
// successfully.
bool storage_load_match(MatchState *state);

// Check if a saved match exists
bool storage_has_saved_match(void);

// Clear saved match
void storage_clear_match(void);
