#include "main_menu.h"
#include "../storage.h"
#include "../tennis.h"
#include "live_score.h"
#include "match_setup.h"

static Window *s_window;
static SimpleMenuLayer *s_menu_layer;
static SimpleMenuItem s_menu_items[3];
static SimpleMenuSection s_menu_section;
static int s_num_items;

// Shared match state (global, used across windows)
static MatchState s_match_state;

static void new_match_callback(int index, void *context) {
  match_setup_window_push();
}

static void resume_match_callback(int index, void *context) {
  if (storage_load_match(&s_match_state)) {
    live_score_window_push(&s_match_state);
  }
}

static void remote_mode_callback(int index, void *context) {
  live_score_window_push_remote();
}

static void rebuild_menu(Window *window) {
  // Destroy old menu layer if it exists
  if (s_menu_layer) {
    layer_remove_from_parent(simple_menu_layer_get_layer(s_menu_layer));
    simple_menu_layer_destroy(s_menu_layer);
    s_menu_layer = NULL;
  }

  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  s_num_items = 0;

  s_menu_items[s_num_items++] = (SimpleMenuItem){
      .title = "New Match",
      .subtitle = "Start a new tennis match",
      .callback = new_match_callback,
  };

  if (storage_has_saved_match()) {
    s_menu_items[s_num_items++] = (SimpleMenuItem){
        .title = "Resume Match",
        .subtitle = "Continue saved match",
        .callback = resume_match_callback,
    };
  }

  s_menu_items[s_num_items++] = (SimpleMenuItem){
      .title = "Remote Mode",
      .subtitle = "Score via AceTrack app",
      .callback = remote_mode_callback,
  };

  s_menu_section = (SimpleMenuSection){
      .title = "PebTrack",
      .items = s_menu_items,
      .num_items = s_num_items,
  };

  s_menu_layer =
      simple_menu_layer_create(bounds, window, &s_menu_section, 1, NULL);
  layer_add_child(window_layer, simple_menu_layer_get_layer(s_menu_layer));
}

static void window_load(Window *window) { rebuild_menu(window); }

static void window_appear(Window *window) {
  // Rebuild menu every time this window appears
  // so "Resume Match" correctly shows/hides based on saved state
  rebuild_menu(window);
}

static void window_unload(Window *window) {
  if (s_menu_layer) {
    simple_menu_layer_destroy(s_menu_layer);
    s_menu_layer = NULL;
  }
}

void main_menu_window_push(void) {
  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
                                           .load = window_load,
                                           .unload = window_unload,
                                           .appear = window_appear,
                                       });
  window_stack_push(s_window, true);
}
