#include <stdlib.h>
#include "caplesense.h"
#include "caplesenseconfig.h"
#include "game.h"

static volatile int32_t slider_position = -1;
static volatile bool is_touched = false;

// Callback for touch slider input
void slider_callback(void) {
  // Get current position
  int32_t pos = CAPLESENSE_getSliderPosition();

  // Rising edge detected
  if (pos >= 0 && !is_touched) {
      is_touched = true;
      slider_position = pos;
  } else if (pos < 0) {
      // Touch bar released
      is_touched = false;
  }
}

// Sets nextTurn from captured position
void determine_next_turn(void) {
  if (slider_position >= 0) {
      // Left side touched
      if (slider_position < 17) {
          nextTurn = TURN_LEFT;
      } else if (slider_position > 32) {
          nextTurn = TURN_RIGHT;
      }
  }
  // Reset position
  slider_position = -1;
}
