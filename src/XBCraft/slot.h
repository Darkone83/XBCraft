#ifndef _slot_h_
#define _slot_h_

/*---------------------------------------------------------------------------
    XbCraft - slot.h
    Save slots.  Each world has a folder of its own:

        D:\worlds\1\            the files of the world in slot 1
        D:\worlds\1\world.dat   its name and what the menu shows
        D:\worlds\1\backup\     a copy, made by the player or by an upgrade

    A slot is in use if it has a world.dat.  Deletions remove that file first.
    Copies write all files under other names, and then rename them, so a copy
    that fails leaves what was there before.

    A file that exists but cannot be read is never treated as a missing one.
    Nothing is deleted or written over because of it.

    Main thread only.
---------------------------------------------------------------------------*/

#define SLOT_COUNT      3
#define SLOT_NAME_MAX   16          /* letters                             */

typedef struct {
    int   magic, version;
    char  name[SLOT_NAME_MAX + 4];
    int   seed;
    int   mode;                     /* MODE_*                              */
    int   picture;                  /* BIOME_* where the player was last   */
    int   days;
    int   seconds;                  /* time played                         */
    int   stamp;                    /* the highest one was played last     */
} SlotInfo;

/* Makes the folders, moves a world from before v2.0.2 into a free slot, and
   repairs what a power cut interrupted.  Call before any world is opened.  */
void Slot_Init(void);

int  Slot_Current(void);
void Slot_Select(int slot);
const SlotInfo* Slot_Info(int slot);        /* NULL if the slot is free     */

/* Path of a file of the current world.  The string is good for the next few
   calls.                                                                   */
const char* Slot_Path(const char* file);

/* world.dat of the current slot.  Saving is queued on the loader thread.   */
void Slot_Begin(const char* name, int seed, int mode);
void Slot_Save(int picture, int days, int seconds);
int  Slot_Rename(int slot, const char* name);

/* Call before the world in a slot is opened.  Finishes what was interrupted,
   and makes sure that its files can be read.  Returns 0 if not.            */
int  Slot_Check(int slot);
const char* Slot_Problem(void);             /* why the last call failed     */

/* Read up to size bytes of a save file.  Returns 1, 0 if there is no such
   file, or -1 if it cannot be read.  After that, Slot_ReadFailed() is 1 until
   the next Slot_Check(), and the world must not be saved.                  */
int  Slot_ReadFile(const char* path, void* buf, int size, int* got);
int  Slot_ReadFailed(void);
void Slot_FailRead(const char* file);

/* Rename a file with unusable contents to *.bad, so that the next save does
   not replace it.  Slot_TakeDamaged() has the text for the player, or NULL. */
void Slot_SetAside(const char* path);
const char* Slot_TakeDamaged(void);

/* Whole worlds.  None of their files may be open.  Returns 1 if it worked.
   progress gets the work done and the total, and may be NULL.              */
typedef void (*SlotProgress)(int done, int total);
int  Slot_Copy(int from, int to, SlotProgress progress);
int  Slot_Backup(int slot, SlotProgress progress);
int  Slot_HasBackup(int slot);
int  Slot_Restore(int slot, SlotProgress progress);
void Slot_Delete(int slot);                 /* with its backup              */
void Slot_Erase(int slot);                  /* the files, for a new game    */

/* A backup that Slot_Init() puts back, unless Slot_UpgradeDone() is called
   before the power goes out.                                               */
int  Slot_UpgradeBegin(void);
void Slot_UpgradeDone(void);
int  Slot_UpgradeUndo(void);

#endif /* _slot_h_ */
