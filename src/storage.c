#include "storage.h"
#include <pebble.h>

// Pebble persist_write_data limit is 256 bytes per key.
// MatchState is larger, so we split it across multiple keys.
#define CHUNK_SIZE 256

static int get_num_chunks(void) {
  int total = (int)sizeof(MatchState);
  return (total + CHUNK_SIZE - 1) / CHUNK_SIZE;
}

void storage_save_match(const MatchState *state) {
  const uint8_t *data = (const uint8_t *)state;
  int total = (int)sizeof(MatchState);
  int num_chunks = get_num_chunks();

  for (int i = 0; i < num_chunks; i++) {
    int offset = i * CHUNK_SIZE;
    int remaining = total - offset;
    int size = (remaining < CHUNK_SIZE) ? remaining : CHUNK_SIZE;
    persist_write_data(STORAGE_KEY_MATCH_DATA_BASE + i, data + offset, size);
  }
  persist_write_bool(STORAGE_KEY_HAS_SAVED, true);
}

bool storage_load_match(MatchState *state) {
  if (!storage_has_saved_match())
    return false;

  uint8_t *data = (uint8_t *)state;
  int total = (int)sizeof(MatchState);
  int num_chunks = get_num_chunks();

  for (int i = 0; i < num_chunks; i++) {
    int offset = i * CHUNK_SIZE;
    int remaining = total - offset;
    int size = (remaining < CHUNK_SIZE) ? remaining : CHUNK_SIZE;
    int bytes =
        persist_read_data(STORAGE_KEY_MATCH_DATA_BASE + i, data + offset, size);
    if (bytes != size)
      return false;
  }
  return true;
}

bool storage_has_saved_match(void) {
  return persist_exists(STORAGE_KEY_HAS_SAVED) &&
         persist_read_bool(STORAGE_KEY_HAS_SAVED);
}

void storage_clear_match(void) {
  int num_chunks = get_num_chunks();
  for (int i = 0; i < num_chunks; i++) {
    persist_delete(STORAGE_KEY_MATCH_DATA_BASE + i);
  }
  persist_delete(STORAGE_KEY_HAS_SAVED);
}
