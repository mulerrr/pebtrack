#include "action_menu_window.h"
#include "../storage.h"
#include "match_summary.h"

static Window *s_window;
static SimpleMenuLayer *s_menu_layer;
static SimpleMenuSection s_sections[1];
static SimpleMenuItem s_items[3];
static MatchState *s_match_state;

static void undo_callback(int index, void *context) {
  if (tennis_undo_point(s_match_state)) {
    storage_save_match(s_match_state);
    vibes_short_pulse();
  }
  // Pop this menu, return to live score
  window_stack_pop(true);
}

static void pause_callback(int index, void *context) {
  // Save and go back to main menu (pop action menu + live score)
  storage_save_match(s_match_state);
  vibes_short_pulse();
  // Pop action menu
  window_stack_pop(false);
  // Pop live score
  window_stack_pop(true);
}

static void end_match_callback(int index, void *context) {
  tennis_end_match_early(s_match_state);
  storage_clear_match();
  vibes_long_pulse();
  // Pop action menu first
  window_stack_pop(false);
  // Push match summary (replaces live score conceptually)
  match_summary_window_push(s_match_state);
}

static void window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  s_items[0] = (SimpleMenuItem){
      .title = "Undo",
      .subtitle = "Undo last point",
      .callback = undo_callback,
  };
  s_items[1] = (SimpleMenuItem){
      .title = "Pause",
      .subtitle = "Save & quit",
      .callback = pause_callback,
  };
  s_items[2] = (SimpleMenuItem){
      .title = "End Match",
      .subtitle = "End match early",
      .callback = end_match_callback,
  };

  s_sections[0] = (SimpleMenuSection){
      .title = "Actions",
      .items = s_items,
      .num_items = 3,
  };

  s_menu_layer = simple_menu_layer_create(bounds, window, s_sections, 1, NULL);
  layer_add_child(window_layer, simple_menu_layer_get_layer(s_menu_layer));
}

static void window_unload(Window *window) {
  simple_menu_layer_destroy(s_menu_layer);
  window_destroy(s_window);
  s_window = NULL;
}

void action_menu_window_push(MatchState *state) {
  s_match_state = state;
  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
                                           .load = window_load,
                                           .unload = window_unload,
                                       });
  window_stack_push(s_window, true);
}
