#ifndef GAME_H
#define GAME_H

#include <stdbool.h>

#define NUMBER_OF_BOARD_ROWS 3
#define NUMBER_OF_BOARD_COLS 8
#define MAX_SNAKE_LENGTH     37
#define BUFFER_CAPACITY      (MAX_SNAKE_LENGTH + 2)
#define STEP_SPEED           500 //msec

typedef enum {
  TURN_STRAIGHT,
  TURN_LEFT,
  TURN_RIGHT
} turn_t;

typedef enum {
  DIR_UP,
  DIR_DOWN,
  DIR_LEFT,
  DIR_RIGHT
} direction_t;

typedef struct {
  int row;
  int col;
} coordinate_t;

typedef struct {
  coordinate_t coord1;
  coordinate_t coord2;
} segment_t;

typedef struct circ_bbuf_t {
  coordinate_t node[BUFFER_CAPACITY];
  int head;
  int tail;
  int length;
} circ_bbuf_t;

extern int snakeLength;
extern bool isGameOver;
extern turn_t nextTurn;
extern direction_t direction;
extern circ_bbuf_t snakeBody;
extern segment_t foodSegment;

void resetNextTurn(void);
void rotateDirectionLeft(void);
void rotateDirectionRight(void);
void changeDirection(void);
coordinate_t nextCoordinate(coordinate_t current);

void game(void);
void game_init(void);
void game_step(void);
void game_setNextTurn(turn_t turn);

bool game_isGameOver(void);
int game_getSnakeLength(void);
segment_t game_getFoodSegment(void);
coordinate_t game_getSnakeHead(void);
coordinate_t game_getSnakeTail(void);
bool is_node_in_snake(const coordinate_t *node);


coordinate_t circ_bbuf_get(const circ_bbuf_t *buf, int index);

bool coordEquals(const coordinate_t *c1, const coordinate_t *c2);
bool segmentEquals(const segment_t *s1, const segment_t *s2);
bool isPhisicalSegment(const segment_t *seg);

#endif /* GAME_H */
