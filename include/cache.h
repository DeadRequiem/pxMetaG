#ifndef CACHE_H
#define CACHE_H

// Run on a file's data when it is entered, chosen by the extension's first letter.
typedef int (*cache_loader)(void *data, int id);

int cache_id(int code, int c);          // name_code + ((ext letter - 'a') << 16)
int cache_name_id(char *name, int c);
int cache_file_id(char *name);
void *GV_GetCache(int id);
int cache_add(int id, void *data);      // -1 if the id exists or the table is full
void cache_set_loader(int c, cache_loader loader);
void cache_clear_loaders(void);
void cache_clear(void);
void cache_save_kept(void);
void cache_restore_kept(void);
int cache_enter_file(void *data, int id, int mode);

#endif
