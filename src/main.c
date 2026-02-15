#include "windows/main_menu.h"
#include <pebble.h>

static void init(void) {
  // Initialize AppMessage for PebbleKit JS communication
  app_message_open(app_message_inbox_size_maximum(),
                   app_message_outbox_size_maximum());

  main_menu_window_push();
}

static void deinit(void) {
  app_message_deregister_callbacks();
  window_stack_pop_all(false);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
