// The movie table of ZMOVIE.STR: read from its first sector at start-up and kept resident.
#include "sdk.h"
#include "mem.h"
#include "resident.h"
#include "fs.h"
#include "mts_new.h"

fs_movie_table *fs_movies = 0;

void FS_MovieFileInit(void *buf, int sector)
{
    fs_movie *m;
    int i;

    if (sector < 150) {                 // position.c gives 0 for a ZMOVIE.STR stored as plain data
        printf("movie file is wrong\n");
        fs_movies = 0;
        return;
    }
    CDBIOS_ReadRequest(buf, sector, 2048, 0);
    while (CDBIOS_ReadSync() > 0) {
        func_8008C088(1);
    }
    printf("MOVIE NUM %d\n", *(int *)buf);
    if (!fs_movies) {
        fs_movies = (fs_movie_table *)resident_alloc(sizeof(fs_movie_table));
    }
    mem_copy(buf, (char *)fs_movies, sizeof(fs_movie_table));
    printf("tablenum %d size %d\n", fs_movies->n, sizeof(fs_movie_table));
    m = fs_movies->movies;
    for (i = fs_movies->n; i > 0; i--, m++) {
        m->pos += sector;               // sectors into the file to a disc sector
        printf("id %d frame %d pos %d\n", m->id, m->frame, m->pos);
    }
}

fs_movie *FS_GetMovieInfo(int id)
{
    fs_movie *m;
    int i;

    if (fs_movies) {
        m = fs_movies->movies;
        for (i = fs_movies->n; i > 0; i--, m++) {
            if (m->id == id) {
                return m;
            }
        }
    }
    return 0;
}
