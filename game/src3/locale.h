#ifndef AOE_LOCALE_H
#define AOE_LOCALE_H 1

enum MessageId { kMsg_missingno, kMsg_setup, kMsg_title, kMsg_quit, kMsg_singleplayer, kMsg_count };

// language localisation routines
const char *lc_str(const char *key);
const char *lc_id(enum MessageId id);

#endif