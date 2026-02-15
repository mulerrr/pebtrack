#include "match_summary.h"
#include "../storage.h"

static Window *s_window;
static const MatchState *s_match_state;

static TextLayer *s_title_layer;
static TextLayer *s_winner_layer;
static TextLayer *s_details_layer;
static TextLayer *s_hint_layer;

static void select_click_handler(ClickRecognizerRef recognizer, void *context) {
  // Pop all the way back to menu
  storage_clear_match();
  window_stack_pop_all(true);
}

static void click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click_handler);
  window_single_click_subscribe(BUTTON_ID_BACK, select_click_handler);
}

static void window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // Title
  s_title_layer = text_layer_create(GRect(0, 10, bounds.size.w, 30));
  if (s_match_state->ended_early) {
    text_layer_set_text(s_title_layer, "Match Ended");
  } else {
    text_layer_set_text(s_title_layer, "Match Over!");
  }
  text_layer_set_font(s_title_layer,
                      fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(s_title_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_title_layer));

  // Winner
  static char winner_buf[32];
  snprintf(winner_buf, sizeof(winner_buf), "Winner: P%d",
           s_match_state->winner + 1);
  s_winner_layer = text_layer_create(GRect(0, 48, bounds.size.w, 30));
  text_layer_set_text(s_winner_layer, winner_buf);
  text_layer_set_font(s_winner_layer,
                      fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(s_winner_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_winner_layer));

  // Set details
  static char details_buf[64];
  tennis_get_set_details(s_match_state, details_buf, sizeof(details_buf));
  s_details_layer = text_layer_create(GRect(0, 85, bounds.size.w, 40));
  text_layer_set_text(s_details_layer, details_buf);
  text_layer_set_font(s_details_layer,
                      fonts_get_system_font(FONT_KEY_GOTHIC_18));
  text_layer_set_text_alignment(s_details_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_details_layer));

  // Hint
  s_hint_layer =
      text_layer_create(GRect(0, bounds.size.h - 24, bounds.size.w, 20));
  text_layer_set_text(s_hint_layer, "Press any to return");
  text_layer_set_font(s_hint_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_text_alignment(s_hint_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_hint_layer));

  window_set_click_config_provider(window, click_config_provider);

  // Victory vibration
  vibes_double_pulse();
}

static void window_unload(Window *window) {
  text_layer_destroy(s_title_layer);
  text_layer_destroy(s_winner_layer);
  text_layer_destroy(s_details_layer);
  text_layer_destroy(s_hint_layer);
}

void match_summary_window_push(const MatchState *state) {
  s_match_state = state;

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
                                           .load = window_load,
                                           .unload = window_unload,
                                       });
  window_stack_push(s_window, true);
}
