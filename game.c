#include "game.h"
#include <stdlib.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "timing.h"
#include "display.h"
#include "random.h"
#include "input.h"


turn_t nextTurn = TURN_STRAIGHT;
direction_t direction = DIR_RIGHT;

circ_bbuf_t snakeBody;
segment_t foodSegment;

int snakeLength = 1;
bool isGameOver = false;


// Initialize circular buffer
static void circ_bbuf_init(circ_bbuf_t *buf)
{
  buf->head = -1;
  buf->tail = 0;
  buf->length = 0;
}

// Circular buffer push
static void circ_bbuf_push(circ_bbuf_t *buf, coordinate_t item)
{
  buf->head = (buf->head + 1) % BUFFER_CAPACITY;
  buf->node[buf->head] = item;
  buf->length++;
}

// Pop tail element of circular buffer
static coordinate_t circ_bbuf_pop_tail(circ_bbuf_t *buf)
{
  coordinate_t item = buf->node[buf->tail];
  buf->tail = (buf->tail + 1) % BUFFER_CAPACITY;
  buf->length--;
  return item;
}

// Peek head of circular buffer
static coordinate_t circ_bbuf_peek_head(const circ_bbuf_t *buf)
{
  return buf->node[buf->head];
}

// Get an element of a circular buffer
coordinate_t circ_bbuf_get(const circ_bbuf_t *buf, int index)
{
  return buf->node[(buf->tail + index) % BUFFER_CAPACITY];
}

// Direction reset
void resetNextTurn(void)
{
  nextTurn = TURN_STRAIGHT;
}

// Rotate current direction by +90°
void rotateDirectionLeft(void)
{
  switch (direction) {
    case DIR_UP:
      direction = DIR_LEFT;
      break;
    case DIR_DOWN:
      direction = DIR_RIGHT;
      break;
    case DIR_LEFT:
      direction = DIR_DOWN;
      break;
    case DIR_RIGHT:
      direction = DIR_UP;
      break;
  }
}

// Rotate current direction by -90°
void rotateDirectionRight(void)
{
  switch (direction) {
    case DIR_UP:
      direction = DIR_RIGHT;
      break;
    case DIR_DOWN:
      direction = DIR_LEFT;
      break;
    case DIR_LEFT:
      direction = DIR_UP;
      break;
    case DIR_RIGHT:
      direction = DIR_DOWN;
      break;
  }
}

// Rotate current direction according to nextTurn
void changeDirection(void)
{
  switch (nextTurn) {
    case TURN_LEFT:
      rotateDirectionLeft();
      break;
    case TURN_RIGHT:
      rotateDirectionRight();
      break;
    default:
      break;
  }
}

// Determine next coordinate from direction
coordinate_t nextCoordinate(coordinate_t current)
{
  coordinate_t next = current;
  switch (direction) {
    case DIR_UP:
      if (current.row == 0) {
        next.row = NUMBER_OF_BOARD_ROWS - 1;
      } else {
        next.row--;
      }
      break;
    case DIR_DOWN:
      if (current.row == NUMBER_OF_BOARD_ROWS - 1) {
        next.row = 0;
      } else {
        next.row++;
      }
      break;
    case DIR_LEFT:
      if (current.col == 0) {
        next.col = NUMBER_OF_BOARD_COLS - 1;
      } else {
        next.col--;
      }
      break;
    case DIR_RIGHT:
      if (current.col == NUMBER_OF_BOARD_COLS - 1) {
        next.col = 0;
      } else {
        next.col++;
      }
      break;
  }
  return next;
}

// Check if two nodes are the same
bool coordEquals(const coordinate_t *c1, const coordinate_t *c2)
{
  return (c1->row == c2->row && c1->col == c2->col);
}

// Check if two segments are the same
bool segmentEquals(const segment_t *s1, const segment_t *s2)
{
  return (coordEquals(&(s1->coord1), &(s2->coord1)) && coordEquals(&(s1->coord2), &(s2->coord2))) ||
         (coordEquals(&(s1->coord1), &(s2->coord2)) && coordEquals(&(s1->coord2), &(s2->coord1)));
}

// Check if a pair of nodes correspond to a physical segment
bool isPhisicalSegment(const segment_t *seg)
{
  int dRow = seg->coord1.row - seg->coord2.row;
  if (dRow < 0) {
    dRow = -dRow;
  }
  int dCol = seg->coord1.col - seg->coord2.col;
  if (dCol < 0) {
    dCol = -dCol;
  }
  return ((dRow == 0 && dCol == 1) || (dRow == 1 && dCol == 0));
}

// Check is node is part of the snake's body
bool is_node_in_snake(const coordinate_t *node) {
  for (int i = 0; i < snakeBody.length; i++) {
      coordinate_t nodeOfSnake = circ_bbuf_get(&snakeBody, i);
      if (coordEquals(node, &nodeOfSnake)) {
        return true;
      }
    }
  return false;
}

// Initialize the game at the start of the program
void game_start_init(void)
{
  // Initialize the circular buffer representing the snake's body
  circ_bbuf_init(&snakeBody);

  // Set the snake's starting coordinates
  coordinate_t tailNode = { 1, 0 };
  coordinate_t headNode = { 1, 1 };

  circ_bbuf_push(&snakeBody, tailNode);
  circ_bbuf_push(&snakeBody, headNode);

  // Set global variables
  snakeLength = 1;
  direction = DIR_RIGHT;
  nextTurn = TURN_STRAIGHT;
  isGameOver = false;

  // Place new food segment randomly
  new_food(&foodSegment);
}

// Step the game
void game_step(void)
{
  // Set nextTurn from captured touch bar position
  determine_next_turn();
  // Rotate snake head and reset nextTurn
  changeDirection();
  resetNextTurn();

  // Get current and next position of the snake head
  coordinate_t currentHead = circ_bbuf_peek_head(&snakeBody);
  coordinate_t nextHead = nextCoordinate(currentHead);

  // The snake head's new segment position
  segment_t newSegment;
  newSegment.coord1 = currentHead;
  newSegment.coord2 = nextHead;

  // If the snake ate food, increase length and set ateFood
  bool ateFood = false;
  if (isPhisicalSegment(&newSegment) && segmentEquals(&newSegment, &foodSegment)) {
    ateFood = true;
    snakeLength++;
  }

  // Move the snake's tail forward
  if (!ateFood) {
    circ_bbuf_pop_tail(&snakeBody);
  }

  // Game over if snake bites into itself
    if (is_node_in_snake(&nextHead)) {
      isGameOver = true;
      return;
    }

  // Move the snake's head forward
  circ_bbuf_push(&snakeBody, nextHead);

  // Place new food if snake ate it, game over if snake is too long
  if (ateFood) {
    if (snakeLength >= MAX_SNAKE_LENGTH) {
      isGameOver = true;
    } else {
      if (!new_food(&foodSegment)) {
          isGameOver = true;
      }
    }
  }
}

// Main function of the game program
void game() {
  game_start_init();
  while(!isGameOver) {
      display_frame();
      Delay(STEP_SPEED);
      game_step();
  }
  game_over_blink();
}
