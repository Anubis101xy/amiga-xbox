/* An options window: rows of choices, sliders and actions, Workbench style. */
#pragma once
#include <stddef.h>
#include <stdbool.h>

typedef enum { OPT_CHOICE, OPT_SLIDER, OPT_ACTION, OPT_TEXT } opt_kind;

typedef struct opt_s opt_t;
struct opt_s {
    opt_kind kind;
    const char *label;
    const char *help;        /* shown at the bottom while the row is selected */
    int  value;              /* CHOICE: index 0..count-1; SLIDER: the value */
    int  count;              /* CHOICE: number of values */
    /* CHOICE: name of value i; SLIDER: text for value i; TEXT: the text */
    const char *(*name)(const opt_t *o, int i, char *buf, size_t n);
    int  min, max, step;     /* SLIDER */
    int  id;                 /* for the caller */
};

/* Draws the window with row sel selected (rows scroll as needed). */
void options_draw(const char *title, const opt_t *opts, int n, int sel);
/* Left (-1) or right (+1) on a row: changes its value. True if it changed. */
bool options_change(opt_t *o, int dir);
