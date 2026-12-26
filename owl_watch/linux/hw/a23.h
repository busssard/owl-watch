#ifndef A23_H
#define A23_H
#include "mt6261.h"
#define FAST __attribute__((section(".fastcode")))           /* runs in the memory inside the chip */
typedef struct { uint8_t sda, scl; } Bus;
void pin_mode(unsigned p, unsigned mode); void pin_dir(unsigned p, int out); void pin_put(unsigned p, int v); int pin_get(unsigned p); void pin_pull(unsigned p, int how);
const Bus *bus_number(int i); void bus_open(const Bus *b); int bus_ack(const Bus *b, unsigned addr); int bus_read(const Bus *b, unsigned addr, unsigned reg, uint8_t *d, int n); int bus_write(const Bus *b, unsigned addr, unsigned reg, unsigned v);
int touch_open(void); int touch_read(int *x, int *y);
int motion_open(void); int motion_steps(uint32_t *n); int motion_raw(int *v); int motion_glass(int *v); void motion_turn(int x, int y, int z); int motion_way(void);
void battery_open(void); int battery_mv(void); int battery_percent(int mv); int plugged(void); int power_key(void);
void motor(int on); void torch(int on); void camera_power(int on); void light(int level); void light_by(int step, int promille);
int blit(const uint16_t *p, int n);      /* lcdgfx.c */
#endif
