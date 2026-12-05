/* Favourites and recently played games (indexes into games[]). */
#pragma once
#include "library.h"

#define MAX_RECENT 30

void lists_load(void);                 /* after scanning the games */
bool lists_is_fav(int game);
bool lists_toggle_fav(int game);       /* returns whether it is now a favourite */
void lists_played(int game);           /* to the top of the recently played */
int  lists_favourites(int *out, int max);   /* in list order */
int  lists_recent(int *out, int max);       /* newest first */
