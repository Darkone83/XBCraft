#ifndef _db_h_
#define _db_h_

/*---------------------------------------------------------------------------
    XbCraft - db.h
    Migration of v1.1 block edits (D:\craft.db) into chunks.dat.

    File format:
        SaveHeader           magic 'XBCR', version, player state, count
        BlockEntry[nblocks]  int x,y,z,w per entry
---------------------------------------------------------------------------*/

#include "grid.h"

void db_enable(void);
void db_disable(void);
int  get_db_enabled(void);

int  db_init(const char* path);
void db_close(void);
void db_abandon(void);              /* close it, and leave the file alone   */

/* Write the file if edits have been taken out of it.  Call this only after
   the chunks that received them have been stored.                         */
void db_commit(void);

int  db_load_state(float* x, float* y, float* z, float* rx, float* ry);

void db_lift(int dy);            /* move all edits up                      */
int  db_chunk_at(int i, int* p, int* q);    /* chunk of edit i.  0 at the end */
int  db_has_blocks(void);        /* 1 while old edits are left              */

int  db_chunk_has_blocks(int p, int q);

/* Move all edits for chunk (p,q) into g.  Returns the number moved.       */
int  db_take_blocks(BlockGrid* g, int p, int q);

#endif /* _db_h_ */
