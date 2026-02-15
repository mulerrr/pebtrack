#include "windows/main_menu.h"
#include <pebble.h>

static void init(void) { main_menu_window_push(); }

static void deinit(void) { window_stack_pop_all(false); }

int main(void) {
  init();
  app_event_loop();
  deinit();
}
