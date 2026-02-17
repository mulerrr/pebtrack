#include "live_score.h"
#include "../storage.h"
#include "action_menu_window.h"
#include "match_summary.h"

static Window *s_window;
static MatchState *s_match_state;

// Remote mode flag
static bool s_remote_mode = false;

// Background canvas
static Layer *s_canvas_layer;

// Text layers
static TextLayer *s_set_label_layer; // "Set 1" top-left
static TextLayer *s_clock_layer;     // Clock top-right
static TextLayer *s_p1_label_layer;  // "P1: Serve" or "P1"
static TextLayer *s_p1_score_layer;  // Large "40"
static TextLayer *s_p1_games_layer;  // "2  0  0" per-set games
static TextLayer *s_p2_games_layer;  // "0  0  0" per-set games
static TextLayer *s_p2_score_layer;  // Large "30"
static TextLayer *s_p2_label_layer;  // "P2" or "P2: Serve"

// Layout: screen is 144x168 on basalt
#define MID_Y 84

// AppMessage keys (must match package.json messageKeys)
#define KEY_ACTION 0
#define KEY_SCORE_P1 1
#define KEY_SCORE_P2 2
#define KEY_GAMES_P1 3
#define KEY_GAMES_P2 4
#define KEY_SETS_P1 5
#define KEY_SETS_P2 6
#define KEY_SERVER 7
#define KEY_PLAYER1_NAME 8
#define KEY_PLAYER2_NAME 9

// ── AppMessage: send action to phone ──

static void send_action(uint8_t action) {
  DictionaryIterator *iter;
  AppMessageResult result = app_message_outbox_begin(&iter);
  if (result != APP_MSG_OK) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Outbox begin failed: %d", (int)result);
    return;
  }
  dict_write_uint8(iter, KEY_ACTION, action);
  result = app_message_outbox_send();
  if (result != APP_MSG_OK) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Outbox send failed: %d", (int)result);
  }
}

// Remote score display buffers
static char s_remote_p1_score[8] = "0";
static char s_remote_p2_score[8] = "0";
static int s_remote_games_p1 = 0;
static int s_remote_games_p2 = 0;
static int s_remote_sets_p1 = 0;
static int s_remote_sets_p2 = 0;
static int s_remote_server = 0; // 0=P1, 1=P2
static char s_remote_p1_name[16] = "P1";
static char s_remote_p2_name[16] = "P2";

// Forward declarations
static void update_remote_display(void);
static void update_display(void);

// Convert point int back to tennis string
static const char *point_int_to_string(int p) {
  switch (p) {
  case 0:
    return "0";
  case 15:
    return "15";
  case 30:
    return "30";
  case 40:
    return "40";
  case 50:
    return "Ad";
  default: {
    static char buf[8];
    snprintf(buf, sizeof(buf), "%d", p);
    return buf;
  }
  }
}

// Handle score sync from phone (via JS companion)
static void inbox_received_handler(DictionaryIterator *iter, void *context) {
  if (!s_remote_mode)
    return;

  Tuple *score_p1 = dict_find(iter, KEY_SCORE_P1);
  Tuple *score_p2 = dict_find(iter, KEY_SCORE_P2);
  Tuple *games_p1 = dict_find(iter, KEY_GAMES_P1);
  Tuple *games_p2 = dict_find(iter, KEY_GAMES_P2);
  Tuple *sets_p1 = dict_find(iter, KEY_SETS_P1);
  Tuple *sets_p2 = dict_find(iter, KEY_SETS_P2);

  if (score_p1) {
    snprintf(s_remote_p1_score, sizeof(s_remote_p1_score), "%s",
             point_int_to_string((int)score_p1->value->int32));
  }
  if (score_p2) {
    snprintf(s_remote_p2_score, sizeof(s_remote_p2_score), "%s",
             point_int_to_string((int)score_p2->value->int32));
  }
  if (games_p1)
    s_remote_games_p1 = (int)games_p1->value->int32;
  if (games_p2)
    s_remote_games_p2 = (int)games_p2->value->int32;
  if (sets_p1)
    s_remote_sets_p1 = (int)sets_p1->value->int32;
  if (sets_p2)
    s_remote_sets_p2 = (int)sets_p2->value->int32;

  Tuple *server = dict_find(iter, KEY_SERVER);
  Tuple *p1_name = dict_find(iter, KEY_PLAYER1_NAME);
  Tuple *p2_name = dict_find(iter, KEY_PLAYER2_NAME);

  if (server)
    s_remote_server = (int)server->value->int32;

  if (p1_name)
    snprintf(s_remote_p1_name, sizeof(s_remote_p1_name), "%s",
             p1_name->value->cstring);
  if (p2_name)
    snprintf(s_remote_p2_name, sizeof(s_remote_p2_name), "%s",
             p2_name->value->cstring);

  // Update display with remote data
  update_remote_display();
}

static void inbox_dropped_handler(AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_ERROR, "Message dropped: %d", (int)reason);
}

// ── Background drawing ──

static void canvas_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);

  // P1 section (top half)
#ifdef PBL_COLOR
  graphics_context_set_fill_color(ctx, GColorLightGray);
#else
  graphics_context_set_fill_color(ctx, GColorWhite);
#endif
  graphics_fill_rect(ctx, GRect(0, 0, bounds.size.w, MID_Y), 0, GCornerNone);

  // P2 section (bottom half)
#ifdef PBL_COLOR
  graphics_context_set_fill_color(ctx, GColorYellow);
#else
  graphics_context_set_fill_color(ctx, GColorBlack);
#endif
  graphics_fill_rect(ctx, GRect(0, MID_Y, bounds.size.w, bounds.size.h - MID_Y),
                     0, GCornerNone);
}

// ── Clock ──

static void update_clock(void) {
  static char clock_buf[6];
  clock_copy_time_string(clock_buf, sizeof(clock_buf));
  text_layer_set_text(s_clock_layer, clock_buf);
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  update_clock();
}

// ── Remote display update (score synced from AceTrack) ──

static void update_remote_display(void) {
  static char set_buf[16];
  static char p1_label_buf[32];
  static char p2_label_buf[32];
  static char p1_games_buf[24];
  static char p2_games_buf[24];

  snprintf(set_buf, sizeof(set_buf), "REMOTE");
  text_layer_set_text(s_set_label_layer, set_buf);

  // Server Indicator
  if (s_remote_server == 0) {
    snprintf(p1_label_buf, sizeof(p1_label_buf), "%s: Serve", s_remote_p1_name);
    snprintf(p2_label_buf, sizeof(p2_label_buf), "%s", s_remote_p2_name);
  } else {
    snprintf(p1_label_buf, sizeof(p1_label_buf), "%s", s_remote_p1_name);
    snprintf(p2_label_buf, sizeof(p2_label_buf), "%s: Serve", s_remote_p2_name);
  }

  text_layer_set_text(s_p1_label_layer, p1_label_buf);
  text_layer_set_text(s_p2_label_layer, p2_label_buf);

  // Point scores
  text_layer_set_text(s_p1_score_layer, s_remote_p1_score);
  text_layer_set_text(s_p2_score_layer, s_remote_p2_score);

  // Games/Sets
  snprintf(p1_games_buf, sizeof(p1_games_buf), "S:%d  G:%d", s_remote_sets_p1,
           s_remote_games_p1);
  snprintf(p2_games_buf, sizeof(p2_games_buf), "S:%d  G:%d", s_remote_sets_p2,
           s_remote_games_p2);
  text_layer_set_text(s_p1_games_layer, p1_games_buf);
  text_layer_set_text(s_p2_games_layer, p2_games_buf);

  update_clock();
}

// ── Local display update ──

static void update_display(void) {
  static char set_buf[16];
  static char p1_label_buf[16];
  static char p2_label_buf[16];
  static char p1_games_buf[24];
  static char p2_games_buf[24];

  // Set label (top-left)
  if (s_match_state->current.is_tiebreak) {
    snprintf(set_buf, sizeof(set_buf), "TB");
  } else {
    snprintf(set_buf, sizeof(set_buf), "Set %d",
             s_match_state->current.current_set + 1);
  }
  text_layer_set_text(s_set_label_layer, set_buf);

  // Player labels with serve indicator
  uint8_t server = tennis_get_serving_player(s_match_state);
  if (server == 0) {
    snprintf(p1_label_buf, sizeof(p1_label_buf), "P1: Serve");
    snprintf(p2_label_buf, sizeof(p2_label_buf), "P2");
  } else {
    snprintf(p1_label_buf, sizeof(p1_label_buf), "P1");
    snprintf(p2_label_buf, sizeof(p2_label_buf), "P2: Serve");
  }
  text_layer_set_text(s_p1_label_layer, p1_label_buf);
  text_layer_set_text(s_p2_label_layer, p2_label_buf);

  // Individual player scores (large)
  text_layer_set_text(s_p1_score_layer,
                      tennis_get_point_string(s_match_state, 0));
  text_layer_set_text(s_p2_score_layer,
                      tennis_get_point_string(s_match_state, 1));

  // Per-set games
  tennis_get_player_games_per_set(s_match_state, 0, p1_games_buf,
                                  sizeof(p1_games_buf));
  text_layer_set_text(s_p1_games_layer, p1_games_buf);

  tennis_get_player_games_per_set(s_match_state, 1, p2_games_buf,
                                  sizeof(p2_games_buf));
  text_layer_set_text(s_p2_games_layer, p2_games_buf);

  update_clock();
}

// ── Button Handlers ──

static void up_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_remote_mode) {
    // Remote mode: send P1 point to AceTrack
    send_action(0);
    vibes_short_pulse();
    return;
  }

  bool match_over = tennis_add_point(s_match_state, 0);
  storage_save_match(s_match_state);
  vibes_short_pulse();
  if (match_over) {
    match_summary_window_push(s_match_state);
    storage_clear_match();
  } else {
    update_display();
  }
}

static void down_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_remote_mode) {
    // Remote mode: send P2 point to AceTrack
    send_action(1);
    vibes_short_pulse();
    return;
  }

  bool match_over = tennis_add_point(s_match_state, 1);
  storage_save_match(s_match_state);
  vibes_short_pulse();
  if (match_over) {
    match_summary_window_push(s_match_state);
    storage_clear_match();
  } else {
    update_display();
  }
}

static void select_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_remote_mode) {
    // Remote mode: send Undo to AceTrack
    send_action(2);
    vibes_short_pulse();
    return;
  }

  action_menu_window_push(s_match_state);
}

static void back_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (!s_remote_mode) {
    storage_save_match(s_match_state);
  }
  window_stack_pop(true);
}

static void click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, up_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click_handler);
  window_single_click_subscribe(BUTTON_ID_BACK, back_click_handler);
}

// ── Helpers to create transparent text layers ──

static TextLayer *create_text_layer(GRect frame, GFont font,
                                    GTextAlignment align) {
  TextLayer *layer = text_layer_create(frame);
  text_layer_set_background_color(layer, GColorClear);
  text_layer_set_text_color(layer, GColorBlack);
  text_layer_set_font(layer, font);
  text_layer_set_text_alignment(layer, align);
  return layer;
}

// ── Window lifecycle ──

static void window_appear(Window *window) {
  if (s_remote_mode) {
    update_remote_display();
  } else {
    update_display();
  }
}

static void window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  int w = bounds.size.w;

  // Canvas for colored backgrounds
  s_canvas_layer = layer_create(bounds);
  layer_set_update_proc(s_canvas_layer, canvas_update_proc);
  layer_add_child(window_layer, s_canvas_layer);

  // -- P1 Section (top half: y=0 to MID_Y) --

  // "Set 1" or "REMOTE" top-left
  s_set_label_layer = create_text_layer(
      GRect(4, 0, w / 2, 18), fonts_get_system_font(FONT_KEY_GOTHIC_14),
      GTextAlignmentLeft);
  layer_add_child(window_layer, text_layer_get_layer(s_set_label_layer));

  // Clock top-right
  s_clock_layer = create_text_layer(GRect(w / 2, 0, w / 2 - 4, 18),
                                    fonts_get_system_font(FONT_KEY_GOTHIC_14),
                                    GTextAlignmentRight);
  layer_add_child(window_layer, text_layer_get_layer(s_clock_layer));

  // "P1: Serve" centered
  s_p1_label_layer = create_text_layer(
      GRect(0, 16, w, 18), fonts_get_system_font(FONT_KEY_GOTHIC_14),
      GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_p1_label_layer));

  // P1 large score
  s_p1_score_layer = create_text_layer(
      GRect(0, 28, w, 42),
      fonts_get_system_font(FONT_KEY_BITHAM_34_MEDIUM_NUMBERS),
      GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_p1_score_layer));

  // P1 per-set games (just above midpoint)
  s_p1_games_layer = create_text_layer(
      GRect(0, MID_Y - 18, w, 18), fonts_get_system_font(FONT_KEY_GOTHIC_14),
      GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_p1_games_layer));

  // -- P2 Section (bottom half: MID_Y to bottom) --

  // P2 per-set games (just below midpoint)
  s_p2_games_layer = create_text_layer(
      GRect(0, MID_Y, w, 18), fonts_get_system_font(FONT_KEY_GOTHIC_14),
      GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_p2_games_layer));

  // P2 large score
  s_p2_score_layer = create_text_layer(
      GRect(0, MID_Y + 16, w, 42),
      fonts_get_system_font(FONT_KEY_BITHAM_34_MEDIUM_NUMBERS),
      GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_p2_score_layer));

  // "P2" label near bottom
  s_p2_label_layer = create_text_layer(
      GRect(0, bounds.size.h - 20, w, 18),
      fonts_get_system_font(FONT_KEY_GOTHIC_14), GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_p2_label_layer));

  // Setup click config and clock
  window_set_click_config_provider(window, click_config_provider);
  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);

  // Register AppMessage handlers for remote mode
  if (s_remote_mode) {
    app_message_register_inbox_received(inbox_received_handler);
    app_message_register_inbox_dropped(inbox_dropped_handler);
    update_remote_display();
  } else {
    update_display();
  }
}

static void window_unload(Window *window) {
  tick_timer_service_unsubscribe();
  text_layer_destroy(s_set_label_layer);
  text_layer_destroy(s_clock_layer);
  text_layer_destroy(s_p1_label_layer);
  text_layer_destroy(s_p1_score_layer);
  text_layer_destroy(s_p1_games_layer);
  text_layer_destroy(s_p2_games_layer);
  text_layer_destroy(s_p2_score_layer);
  text_layer_destroy(s_p2_label_layer);
  layer_destroy(s_canvas_layer);
}

void live_score_window_push(MatchState *state) {
  s_match_state = state;
  s_remote_mode = false;

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
                                           .load = window_load,
                                           .unload = window_unload,
                                           .appear = window_appear,
                                       });
  window_stack_push(s_window, true);
}

void live_score_window_push_remote(void) {
  s_match_state = NULL;
  s_remote_mode = true;

  // Reset remote score display
  snprintf(s_remote_p1_score, sizeof(s_remote_p1_score), "0");
  snprintf(s_remote_p2_score, sizeof(s_remote_p2_score), "0");
  s_remote_games_p1 = 0;
  s_remote_games_p2 = 0;
  s_remote_sets_p1 = 0;
  s_remote_sets_p2 = 0;

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
                                           .load = window_load,
                                           .unload = window_unload,
                                           .appear = window_appear,
                                       });
  window_stack_push(s_window, true);
}
