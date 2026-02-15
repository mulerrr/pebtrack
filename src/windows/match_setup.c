#include "match_setup.h"
#include "../storage.h"
#include "../tennis.h"
#include "live_score.h"

static Window *s_window;
static TextLayer *s_title_layer;
static TextLayer *s_sets_label_layer;
static TextLayer *s_sets_value_layer;
static TextLayer *s_hint_layer;

static uint8_t s_best_of = 3; // Default best of 3
static MatchState s_match_state;

static void update_sets_display(void) {
  static char sets_buf[16];
  snprintf(sets_buf, sizeof(sets_buf), "Best of %d", s_best_of);
  text_layer_set_text(s_sets_value_layer, sets_buf);
}

static void up_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_best_of == 3) {
    s_best_of = 1;
  } else {
    s_best_of = 3;
  }
  update_sets_display();
}

static void down_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_best_of == 1) {
    s_best_of = 3;
  } else {
    s_best_of = 1;
  }
  update_sets_display();
}

static void select_click_handler(ClickRecognizerRef recognizer, void *context) {
  // Start the match
  MatchConfig config = {
      .best_of_sets = s_best_of,
      .no_ad_scoring = false,
  };
  tennis_init_match(&s_match_state, config);
  storage_save_match(&s_match_state);
  live_score_window_push(&s_match_state);
}

static void click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, up_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click_handler);
}

static void window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // Title
  s_title_layer = text_layer_create(GRect(0, 10, bounds.size.w, 30));
  text_layer_set_text(s_title_layer, "Match Setup");
  text_layer_set_font(s_title_layer,
                      fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(s_title_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_title_layer));

  // Sets label
  s_sets_label_layer = text_layer_create(GRect(0, 50, bounds.size.w, 24));
  text_layer_set_text(s_sets_label_layer, "Sets:");
  text_layer_set_font(s_sets_label_layer,
                      fonts_get_system_font(FONT_KEY_GOTHIC_18));
  text_layer_set_text_alignment(s_sets_label_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_sets_label_layer));

  // Sets value (toggleable)
  s_sets_value_layer = text_layer_create(GRect(0, 74, bounds.size.w, 30));
  text_layer_set_font(s_sets_value_layer,
                      fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(s_sets_value_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_sets_value_layer));
  update_sets_display();

  // Hint
  s_hint_layer =
      text_layer_create(GRect(0, bounds.size.h - 42, bounds.size.w, 40));
  text_layer_set_text(s_hint_layer,
                      "\xe2\x96\xb2\xe2\x96\xbc Toggle  \xe2\x97\x8f Start");
  text_layer_set_font(s_hint_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_text_alignment(s_hint_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_hint_layer));

  window_set_click_config_provider(window, click_config_provider);
}

static void window_unload(Window *window) {
  text_layer_destroy(s_title_layer);
  text_layer_destroy(s_sets_label_layer);
  text_layer_destroy(s_sets_value_layer);
  text_layer_destroy(s_hint_layer);
  window_destroy(s_window); // Destroy the window when it's unloaded
  s_window = NULL;          // Clear the static pointer
}

void match_setup_window_push(void) {
  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
                                           .load = window_load,
                                           .unload = window_unload,
                                       });
  window_stack_push(s_window, true);
}
