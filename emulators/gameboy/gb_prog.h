#ifndef GB_PROG_H
#define GB_PROG_H
#include <stdint.h>
enum { GP_HDR = 16, GP_NOTES_MAX = 4096, GB_CORE_NOTES_MAX = 4096, GP_BODY_MAX = (1 << 20) + GP_HDR + GP_NOTES_MAX };
uint8_t *gp_buffer(int len);              /* the buffer for a body of len bytes, 0 when too large */
int gp_start(int len);                    /* 0 on success, -1 on error with the message in gp_error() */
void gp_file(void);                       /* The next gp_start() takes a user's unmodified .gb or .gbc ROM file without a header or notices. */
const char *gp_error(void);
int gp_loaded(void);
int gp_notes_open(void);
/* buttons: held state of the 10 console buttons (LEFT RIGHT UP DOWN A B X Y START SELECT). nav: LEFT RIGHT UP DOWN A pressed in this frame. */
void gp_update(const uint8_t *buttons, const uint8_t *nav);
void gp_drawn(void);                      /* Call when the host draws. Frame skip uses the number of updates between draws. */
const uint8_t *gp_picture(int *changed);   /* 144 rows of 40 bytes, 2 bits a pixel. If changed is not 0, *changed reports a new picture since the last call. */
int gp_threshold(void);                   /* 1 when the default picture mode of the cart is threshold */
#endif
