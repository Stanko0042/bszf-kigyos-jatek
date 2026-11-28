#include <stdlib.h>
#include "display.h"
#include "segmentlcd.h"
#include "segmentlcd_individual.h"
#include "game.h"
#include "timing.h"

// Array of characters to be printed
static SegmentLCD_LowerCharSegments_TypeDef printChars[MAX_LCD_CHARS] = {0};

static const uint16_t verticalSegVals[] = {
    1 << 5,   // f
    1 << 4    // e
};

static const uint16_t verticalSegValsLast[] = {
    1 << 1,   // b
    1 << 2    // c
};

static const uint16_t horizontalSegVals[] = {
    1,                        // a
    (1 << 6) | (1 << 10),     // g+m
    1 << 3                    // d
};

// Sets a vertical segment in printChars
static void set_vertical_segment(uint8_t segmentIdx, uint8_t charIdx) {
  // If on the right edge
  if (charIdx == NUMBER_OF_BOARD_COLS - 1) {
      printChars[charIdx - 1].raw |= verticalSegValsLast[segmentIdx];
  // Otherwise if valid segment
  } else if (charIdx < NUMBER_OF_BOARD_COLS - 1) {
      printChars[charIdx].raw |= verticalSegVals[segmentIdx];
  }
}

// Sets a horizontal segment in printChars
static void set_horizontal_segment(uint8_t segmentIdx, uint8_t charIdx) {
  // Set if valid segment
  if (charIdx < NUMBER_OF_BOARD_COLS - 1) {
      printChars[charIdx].raw |= horizontalSegVals[segmentIdx];
  }
}

// Check if a pair of nodes are neighbors
static bool check_pair_validity(const coordinate_t *start, const coordinate_t *end) {
  // Distance on both axes
  uint32_t diffx = abs((int)start->col - (int)end->col);
  uint32_t diffy = abs((int)start->row - (int)end->row);

  // True if one of them is 0 and the other is 1
  return ((diffx == 1 && diffy == 0) || (diffx == 0 && diffy == 1));
}

// Set the segment between two nodes
static void set_segment(const coordinate_t *start, const coordinate_t *end) {
  uint32_t segmentIdx;
  uint32_t charIdx;

  // Set charIdx to the smaller column index
  charIdx = start->col;
  if (end->col < start->col) {
      charIdx = end->col;
  }

  // Set segmentIdx to the smaller row index
  segmentIdx = start->row;
  if (end->row < start->row) {
      segmentIdx = end->row;
  }

  // Set either a vertical or a horizontal segment
  if (start->col == end->col) {
      set_vertical_segment(segmentIdx, charIdx);
  } else if (start->row == end->row) {
      set_horizontal_segment(segmentIdx, charIdx);
  }
}

// Clear the current frame
static void clear_frame() {
  for (int i = 0; i < MAX_LCD_CHARS; i++) {
      printChars[i].raw = 0;
  }
}

// Display a frame on the LCD screen
void display_frame() {
  clear_frame();

  // Set the segments of the snake body
  for (int i = 0; i < (snakeBody.length - 1); i++) {
      coordinate_t start = circ_bbuf_get(&snakeBody, i);
      coordinate_t end = circ_bbuf_get(&snakeBody, i+1);

      if (check_pair_validity(&start, &end)) {
          set_segment(&start, &end);
      }
  }

  // Set the segment of the food
  set_segment(&(foodSegment.coord1), &(foodSegment.coord2));

  // Display frame and snake length
  LCD_FreezeEnable(true);
  SegmentLCD_LowerSegments(printChars);
  SegmentLCD_Number(snakeLength);
  LCD_FreezeEnable(false);
}

// Blink decimal points in game over state
void game_over_blink(void)
{
  int dpState = 1;

  while(isGameOver) {
    LCD_FreezeEnable(true);
    SegmentLCD_Symbol(LCD_SYMBOL_DP2, dpState);
    SegmentLCD_Symbol(LCD_SYMBOL_DP3, dpState);
    SegmentLCD_Symbol(LCD_SYMBOL_DP4, dpState);
    SegmentLCD_Symbol(LCD_SYMBOL_DP5, dpState);
    SegmentLCD_Symbol(LCD_SYMBOL_DP6, dpState);
    LCD_FreezeEnable(false);

    dpState = !dpState;

    Delay(500);
  }
}
