/*
  vim:ts=4
  vim:sw=4
*/
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <agon/vdp.h>
#include <agon/keyboard.h>
#include <agon/joystick.h>
#include <agon/gpio.h>
#include "common.h"

typedef struct {
    int id;
    int gs;
    char fname[12];
    char title[20];
    char clue[30];
    int state;
} PUZZINFO; 

typedef struct {
    int x;
    int y;
} PUZZLE_LAYOUT;

typedef struct {
    int gs;
    int headerY;
    int count;
} PUZZLE_GROUP;

const uint8_t screen_mode = 0;

// Maximum grid size
#define MAX_GS 25

uint8_t* grid;
uint8_t* guess;
PUZZINFO* puzzinfo;
PUZZLE_LAYOUT* puzz_layout = NULL;
PUZZLE_GROUP* puzz_groups = NULL;
int puzz_group_count = 0;
int puzz_scroll = 0;
int puzz_max_scroll = 0;
int puzz_tile_size = 64;
int puzz_view_bottom = 464;
int puzz_grid_w = 9;
// puzzinfo.state 
#define PUZ_NEW 0
#define PUZ_DONE 1
#define PUZ_INPROG 2
int num_puzz=0;

CONFIG config;
DIMS dims;
ULENTRY *ulist=NULL, *ulist_current=NULL;
uint16_t nextUndoGroup = 1;
uint16_t currentUndoGroup = 0;
uint8_t* row_counts[MAX_GS];
uint8_t* col_counts[MAX_GS];

//uint8_t keystates[NUMKEYSTATES];

int bm_width = 280; int bm_height = 56;
int bms_width = 210; int bms_height = 42;

bool doActions(int vkey, XY* pcursor);
void sayGoodbye();
void drawScreen(bool recalcCounts);
void drawCursor(XY* pcursor);
void drawClueTotals(XY* pcursor);
int loadDialogGUI(int cid);
int loadFileInfo(char* puzzles_fname);
int loadUserInfo(char* userinfo_fname);
int writeUserInfo(char *userinfo_fname);
void loadPuzzleGuess(int idx);
void buildPuzzleLayout(int picgrid_size, int picgrid_w);
void freePuzzleLayout();
void ensurePuzzleVisible(int idx);
int findPuzzleNeighbor(int idx, int dx, int dy);
bool createGrids(int GS);
void deleteRowColCounts();
void redraw_screen(uint8_t* g);
bool checkWin();

int autoCrossLine(bool isRow, int line);
bool autoCrossCompletedLines();
void autoCrossBlankLines();
bool addUndo(uint8_t x, uint8_t y, uint8_t old_state, uint8_t new_state);
bool deleteList(ULENTRY* ulfrom);
void clearUndoList();
bool undoAction(uint8_t *grid);
bool replayUndoAction(uint8_t *grid);
void printUndoList();
void helpLine(int vline, char *keystr, char *descstr);
void helpLine2(int vline, char *keystr, char *descstr, char*descstr2);
void showHelp(bool bDrawScreen);
void showOptions(bool bDrawScreen);
void showJoystickTest();
void showJoyStatus(int col, int row, const char *label, bool pressed);
void clearTextBand(int row1, int row2);
void drawOptionLine(int vline, int boxWidth, const char *label, const char *value, bool selected, int valueCol);
void loadOptions(const char *fname);
bool saveOptions(const char *fname);
void applyKeyRepeatSetting();
int stepCursorPos(int pos, int delta);
bool doJoystickActions(XY* pcursor);
uint8_t readJoystickInput();
void resetGameJoystick();
void resetMenuJoystick();
uint8_t waitMenuInput();
void waitForAnyInput();
void debugPrep(int X, int Y, int W, int H, int COL);
void clearMemoMarks();

const char spc30[32] = "                              ";
char sbuff[80];

int holdCount = 0;
bool holdDisplayDirty = true;
int shownHoldCount = -1;
bool bPressed = false;

int current_puzzid = 0;

int mark_state_old = 0;
int mark_state_new = 0;
bool joyMarkActive = false;
uint8_t joyMarkButton = 0;

#define NUM_KEY_REPEAT_PRESETS 4
typedef struct {
    const char *name;
    int delay;
    int rate;
} KEYREPEAT;

static const KEYREPEAT keyRepeatPresets[NUM_KEY_REPEAT_PRESETS] = {
    { "SLOW",   500, 250 },
    { "NORMAL", 250, 120 },
    { "FAST",   250, 60 },
    { "TURBO",  250, 33 }
};
   
int main(int argc, char **argv) {
    int vkey=0;

    /* Initialize keyboard buffer to store 16 events (key up and down) */
    kbuf_init(16);
    //openingAnimation();

    vdp_mode(screen_mode);

    vdp_cursor_enable(false);
    //vdp_clear_screen();
    vdp_set_pixel_coordinates();
    resetJoysticks();
    
    // Get the dimension from the command line for now
    int GS = 15;
    if (argc > 1) {
        int a = atoi(argv[1]);
        if (a <= MAX_GS && a >=5 && (a % 5)==0) GS = a;
    }
    init_dims(GS);

    XY cursor;

    // Init a struct to hold config info
    init_config();
    loadOptions("user/options.cfg");

    // Load the puzzle data and user completed game info
    num_puzz = loadFileInfo("data/puzzles.txt");
    loadUserInfo("user/user.txt");

    // check if there is a saved game
    bool bSavedGame = false;
    bool bSavedGameLoaded = false;
    int savedGameID = 0;
    FILE* fsaveid = fopen(".resumeid","rb");
    if (fsaveid) {
        savedGameID = fgetc(fsaveid); // max 255
        fclose(fsaveid);
        bSavedGame = true;
    }

    bool bExit = false;
    while (!bSavedGameLoaded && current_puzzid==0 && !bExit) 
    {
        while (vkey==0)
        {
            clearKeyBuffer(300);
            CLS;
            title("Nonograms by Robogeek", 14, 11);
            load_bitmap_file("data/logo.rgb2", bm_width, bm_height, 0);
            load_bitmap_file("data/logo_small.rgb2", bms_width, bms_height, 1);
            vdp_select_bitmap(0);
            vdp_draw_bitmap((dims.scrWidthPix-bm_width)/2,120);
        
            //msgBoxModal(50,28, BRIGHT_CYAN, BRIGHT_YELLOW);
            setColours(BRIGHT_YELLOW, BLACK);
            centreText("Welcome to Nonograms!", 7);
            setColours(WHITE, BLACK);
            centreText("a picture puzzle game for the Agon", 9);
            setColours(BRIGHT_YELLOW, BLACK);
            centreText("Press H for Help, O for Options, Q to quit, any other key to start", dims.scrHeightChars-10);
            if (bSavedGame) {
                setColours(BRIGHT_WHITE, BLACK);
                sprintf(sbuff, "[R to resume last save #%d]",savedGameID);
                centreText(sbuff, dims.scrHeightChars-8);
            }

            resetMenuJoystick();
            vkey = waitMenuInput();
            CLS;
            vdp_reset_viewports();
            vdp_set_text_viewport(0, dims.scrHeightChars, dims.scrWidthChars, 0);

            if (vkey == KEY_H || vkey == KEY_h) {
                clearKeyBuffer(300);
                showHelp(false);
                vkey = 0;
            }
            if (vkey == KEY_O || vkey == KEY_o) {
                clearKeyBuffer(300);
                showOptions(false);
                vkey = 0;
            }
            if (vkey == KEY_Q || vkey == KEY_q) {
                bExit = true;
                sayGoodbye();
            }
        }
        if (bSavedGame) {
            if (vkey == KEY_R || vkey == KEY_r) {
                clearKeyBuffer(300);
                // resume saved game
                current_puzzid = savedGameID;
                int GS = puzzinfo[current_puzzid-1].gs;
                init_dims(GS);
                if (!createGrids(GS))
                {
                    setColours(BRIGHT_WHITE, BLACK);
                    printf("\nFailed to create grids\n");
                    waitForAnyInput();
                    return -1;
                }
                // load the puzzle
                char filename[30];
                strcpy(filename, "data/");
                strcpy(&(filename[5]), puzzinfo[current_puzzid-1].fname);

                loadBoard(grid, filename);
                // and user saved state (or show the completed puzzle)
                loadPuzzleGuess(current_puzzid-1);
                
                drawScreen(true);
                bSavedGameLoaded = true;
            }
        }

        if (!bSavedGameLoaded && !bExit)
        {
            // Clear the menu key events before showing the puzzle selector;
            // don't clear after the game screen is drawn or the first mark
            // key press can be swallowed.
            clearKeyBuffer(300);
            int retcode = loadDialogGUI(current_puzzid);
            if (retcode < 0) {
                // -1 == error. Exit.
                printf("Error\n");
                goto prog_exit;
            }
        }
        vkey=0;
    }

    if (bSavedGameLoaded || current_puzzid > 0)
    {
        bPressed = false;
        holdCount = 0;
        holdDisplayDirty = true;

        cursor.x = 0;
        cursor.y = 0;
        drawCursor(&cursor);

        applyKeyRepeatSetting();
        resetJoysticks();
        resetGameJoystick();
        bool exit = false;

        /* =========================================================
         * MAIN LOOP 
         */
        do {
            vkey = doKeyPoll();
            if (vkey != 0) {
                exit = doActions(vkey, &cursor);
            }
            if (!exit) {
                exit = doJoystickActions(&cursor);
            }

            // Show Hold count
            // Clear enough width for "Hold: 00" (plus 3-digit counts)
            if (holdDisplayDirty || holdCount != shownHoldCount) {
                debugPrep(dims.scrWidthChars - 16, 1, 15, 1, BRIGHT_WHITE);
                if (holdCount > 0) {
                    printf("Hold: %02d",holdCount);
                }
                shownHoldCount = holdCount;
                holdDisplayDirty = false;
            }
            delay(10);
        } while (!exit);

    }
prog_exit:
    /* =========================================================
     * DeInit
     */
    kbuf_deinit();

    free(puzzinfo);
    freePuzzleLayout();
    free(grid);
    free(guess);
    clearUndoList();
    deleteRowColCounts();
    vdp_cursor_enable(true);
    vdp_write_at_text_cursor();
    TAB(1,38);
    vdp_set_text_colour(15);
    vdp_set_graphics_colour(0,15);
    return 0; 
}

// Fill in crosses for lines that have no clues at all.
// These are trivially complete, so no undo entries are created.
void autoCrossBlankLines()
{
    if (!config.opt_auto_complete) return;

    for (int y = 0; y < dims.gs; y++) {
        bool blank = true;
        for (int k = 0; k < dims.gs; k++) {
            if ((row_counts[y][k] & 0x7F) != 0) {
                blank = false;
                break;
            }
        }
        if (blank) {
            for (int x = 0; x < dims.gs; x++) {
                XY pos;
                pos.x = x;
                pos.y = y;
                uint8_t state = get_grid(guess, &pos);
                if (state == SQ_EMPTY || state == SQ_MEMOA || state == SQ_MEMOB) {
                    set_grid(guess, &pos, SQ_CROSS);
                }
            }
        }
    }
    for (int x = 0; x < dims.gs; x++) {
        bool blank = true;
        for (int k = 0; k < dims.gs; k++) {
            if ((col_counts[x][k] & 0x7F) != 0) {
                blank = false;
                break;
            }
        }
        if (blank) {
            for (int y = 0; y < dims.gs; y++) {
                XY pos;
                pos.x = x;
                pos.y = y;
                uint8_t state = get_grid(guess, &pos);
                if (state == SQ_EMPTY || state == SQ_MEMOA || state == SQ_MEMOB) {
                    set_grid(guess, &pos, SQ_CROSS);
                }
            }
        }
    }
}

// Fill remaining empty or memo squares in a line with crosses.
// Returns the number of squares changed.
int autoCrossLine(bool isRow, int line)
{
    int changed = 0;
    for (int i = 0; i < dims.gs; i++) {
        XY pos;
        if (isRow) {
            pos.x = i;
            pos.y = line;
        } else {
            pos.x = line;
            pos.y = i;
        }
        uint8_t state = get_grid(guess, &pos);
        if (state == SQ_EMPTY || state == SQ_MEMOA || state == SQ_MEMOB) {
            addUndo(pos.x, pos.y, state, SQ_CROSS);
            set_grid(guess, &pos, SQ_CROSS);
            redrawGridSquare(guess, &pos);
            changed++;
        }
    }
    return changed;
}

// Auto-cross any complete lines, repeating to handle cascades caused by
// crosses closing runs in other lines.
bool autoCrossCompletedLines()
{
    if (!config.opt_auto_complete) return false;

    bool anyChange = false;
    bool changed = true;
    while (changed) {
        changed = false;
        for (int y = 0; y < dims.gs; y++) {
            if (isLineComplete(row_counts[y])) {
                if (autoCrossLine(true, y) > 0) changed = true;
            }
        }
        for (int x = 0; x < dims.gs; x++) {
            if (isLineComplete(col_counts[x])) {
                if (autoCrossLine(false, x) > 0) changed = true;
            }
        }
        if (changed) {
            anyChange = true;
            refreshGreyed(guess, row_counts, col_counts);
        }
    }
    if (anyChange) {
        refreshCounts(grid, row_counts, col_counts);
    }
    return anyChange;
}

// Change a square
void doMark(XY* pcursor, uint8_t type, bool noCursorChange)
{
    uint8_t old_state = get_grid(guess, pcursor);
    if (old_state != type && current_puzzid > 0 &&
            puzzinfo[current_puzzid-1].state == PUZ_DONE) {
        puzzinfo[current_puzzid-1].state = PUZ_INPROG;
    }

    currentUndoGroup = nextUndoGroup++;
    if (nextUndoGroup == 0) nextUndoGroup = 1;
    if (!noCursorChange) cursorClear(pcursor, grid, row_counts, col_counts);
    addUndo(pcursor->x, pcursor->y, old_state, type);
    set_grid(guess, pcursor, type);
    redrawGridSquare(guess, pcursor);

    updateGreyed(pcursor, guess, grid, row_counts, col_counts);
    //refreshCounts(grid, row_counts, col_counts);
    show_row_run(grid, pcursor->y, row_counts);
    show_column_run(grid, pcursor->x, col_counts);

    if (type==SQ_FILL || type==SQ_CROSS) 
    {
        autoCrossCompletedLines();
        if (checkWin())
        {
            // Call load dialog
            int retcode = loadDialogGUI(current_puzzid);
            resetGameJoystick();
            if (retcode < 0) {
                printf("Error!\n\n");
                return; // end
            } else if (current_puzzid == 0) {
                CLS;
                drawScreen(false);
            }
            bPressed = false;
            holdCount = 0;
            holdDisplayDirty = true;
            pcursor->x = 0;
            pcursor->y = 0;
        }
    }
    if (!noCursorChange) drawCursor(pcursor);
}

// check if any of the repeatable action keys are still pressed
bool checkRepeatableActions(XY* pcursor)
{
    bool repeatable = false;
    if (getKeyState(KEY_X)==true || getKeyState(KEY_x)==true) {
        if (config.opt_toggle_marks)
        {
            if (get_grid(guess, pcursor) == mark_state_old) {
                doMark(pcursor, mark_state_new, false);
            }
        } else {
            doMark(pcursor, SQ_CROSS, false);
        }
        repeatable=true;
    }
    if (getKeyState(KEY_space)==true || getKeyState(KEY_M)==true || getKeyState(KEY_m)==true) {
        if (config.opt_toggle_marks)
        {
            if (get_grid(guess, pcursor) == mark_state_old) {
                doMark(pcursor, mark_state_new, false);
            }
        } else {
            doMark(pcursor, SQ_FILL, false);
        }
        repeatable=true;
    }
    if (getKeyState(KEY_delete)==true || getKeyState(KEY_D)==true || getKeyState(KEY_d)==true) {
        doMark(pcursor, SQ_EMPTY, false); repeatable=true;
    }
    if (getKeyState(KEY_Z)==true || getKeyState(KEY_z)==true) {
        repeatable=true;
    }
    if (getKeyState(KEY_1)==true) {
        if (config.opt_toggle_marks)
        {
            if (get_grid(guess, pcursor) == mark_state_old) {
                doMark(pcursor, mark_state_new, false);
            }
        } else {
            doMark(pcursor, SQ_MEMOA, false);
        }
        repeatable=true;
    }
    if (getKeyState(KEY_2)==true) {
        if (config.opt_toggle_marks)
        {
            if (get_grid(guess, pcursor) == mark_state_old) {
                doMark(pcursor, mark_state_new, false);
            }
        } else {
            doMark(pcursor, SQ_MEMOB, false);
        }
        repeatable=true;
    }
    if (joyMarkActive) {
        if (get_grid(guess, pcursor) == mark_state_old) {
            doMark(pcursor, mark_state_new, false);
        }
        repeatable = true;
    }
    return repeatable;
}

int stepCursorPos(int pos, int delta)
{
    int next = pos + delta;
    if (next < 0) return config.opt_cursor_wrap ? dims.gs - 1 : 0;
    if (next >= dims.gs) return config.opt_cursor_wrap ? 0 : dims.gs - 1;
    return next;
}

// For each type of key execute action
bool doActions(int vkey, XY* pcursor)
{
    bool endprog = false;

    switch (vkey) {
        case KEY_DOWN:
            if (getKeyState(KEY_DOWN)==true)
            {
                int next = stepCursorPos(pcursor->y, 1);
                if (next != pcursor->y) {
                    cursorClear(pcursor, grid, row_counts, col_counts);
                    pcursor->y = next;
                    drawCursor(pcursor);
                    if (checkRepeatableActions(pcursor)) {
                        holdCount++;
                    } else {
                        holdCount = 0;
                    }
                }
            }
            break;
        case KEY_UP:
            if (getKeyState(KEY_UP)==true)
            {
                int next = stepCursorPos(pcursor->y, -1);
                if (next != pcursor->y) {
                    cursorClear(pcursor, grid, row_counts, col_counts);
                    pcursor->y = next;
                    drawCursor(pcursor);
                    if (checkRepeatableActions(pcursor)) {
                        holdCount++;
                    } else {
                        holdCount = 0;
                    }
                }
            }
            break;
        case KEY_RIGHT:
            if (getKeyState(KEY_RIGHT)==true)
            {
                int next = stepCursorPos(pcursor->x, 1);
                if (next != pcursor->x) {
                    cursorClear(pcursor, grid, row_counts, col_counts);
                    pcursor->x = next;
                    drawCursor(pcursor);
                    if (checkRepeatableActions(pcursor)) {
                        holdCount++;
                    } else {
                        holdCount = 0;
                    }
                }
            }
            break;
        case KEY_LEFT:
            if (getKeyState(KEY_LEFT)==true)
            {
                int next = stepCursorPos(pcursor->x, -1);
                if (next != pcursor->x) {
                    cursorClear(pcursor, grid, row_counts, col_counts);
                    pcursor->x = next;
                    drawCursor(pcursor);
                    if (checkRepeatableActions(pcursor)) {
                        holdCount++;
                    } else {
                        holdCount = 0;
                    }
                }
            }
            break;
        case KEY_X:
        case KEY_x:
            if (getKeyState(KEY_X)==true || getKeyState(KEY_x)==true)
            {
                if (!bPressed)  // No repeat, it messes with the toggle
                {
                    bPressed=true;
                    if (config.opt_toggle_marks)
                    {
                        mark_state_old = get_grid(guess, pcursor);
                        if (mark_state_old == SQ_CROSS)
                        {
                            mark_state_new = SQ_EMPTY;
                        } else {
                            mark_state_new = SQ_CROSS;
                        }
                        doMark(pcursor, mark_state_new, false); holdCount=1;
                    } else {
                        doMark(pcursor, SQ_CROSS, false); holdCount=1;
                    }
                }
            } else {
                bPressed=false;
                holdCount=0;
            }
            break;
        case KEY_space:
        case KEY_M:
        case KEY_m:
            if (getKeyState(KEY_space)==true || getKeyState(KEY_M)==true || getKeyState(KEY_m)==true)
            {
                if (!bPressed)  // No repeat
                {
                    bPressed=true;
                    if (config.opt_toggle_marks)
                    {
                        mark_state_old = get_grid(guess, pcursor);
                        if (mark_state_old == SQ_FILL)
                        {
                            mark_state_new = SQ_EMPTY;
                        } else {
                            mark_state_new = SQ_FILL;
                        }
                        doMark(pcursor, mark_state_new, false); holdCount=1;
                    } else {
                        doMark(pcursor, SQ_FILL, false); holdCount=1;
                    }
                }
            } else {
                bPressed=false;
                holdCount=0;
            }
            break;
        case KEY_delete:
        case KEY_D:
        case KEY_d:
            if (getKeyState(KEY_delete)==true || getKeyState(KEY_D)==true || getKeyState(KEY_d)==true)
            {
                if (!bPressed)
                {
                    bPressed=true;
                    doMark(pcursor, SQ_EMPTY, false); holdCount=1;
                }
            } else {
                bPressed=false;
                holdCount=0;
            }
            break;
        case KEY_1:
            if (getKeyState(KEY_1)==true)
            {
                if (!bPressed)
                {
                    bPressed=true;
                    mark_state_old = get_grid(guess, pcursor);
                    if (config.opt_toggle_marks && mark_state_old == SQ_MEMOA)
                    {
                        mark_state_new = SQ_EMPTY;
                    }
                    else
                    {
                        mark_state_new = SQ_MEMOA;
                    }
                    doMark(pcursor, mark_state_new, false); holdCount=1;
                }
            } else {
                bPressed=false;
                holdCount=0;
            }
            break;
        case KEY_2:
            if (getKeyState(KEY_2)==true)
            {
                if (!bPressed)
                {
                    bPressed=true;
                    mark_state_old = get_grid(guess, pcursor);
                    if (config.opt_toggle_marks && mark_state_old == SQ_MEMOB)
                    {
                        mark_state_new = SQ_EMPTY;
                    }
                    else
                    {
                        mark_state_new = SQ_MEMOB;
                    }
                    doMark(pcursor, mark_state_new, false); holdCount=1;
                }
            } else {
                bPressed=false;
                holdCount=0;
            }
            break;
        case KEY_K:
        case KEY_k:
            if (getKeyState(KEY_K)==true || getKeyState(KEY_k)==true)
            {
                cursorClear(pcursor, grid, row_counts, col_counts);
                clearMemoMarks();
                drawCursor(pcursor);
            }
            break;
        case KEY_Z:
        case KEY_z:
            // Z key can be used to count spaces without changing them
            if (getKeyState(KEY_Z)==true || getKeyState(KEY_z)==true)
            {
                if (!bPressed)
                {
                    bPressed=true;
                    holdCount=1;
                }
            } else {
                bPressed=false;
                holdCount=0;
            }
            break;
        case KEY_C:
        case KEY_c:
            if (getKeyState(KEY_C)==true || getKeyState(KEY_c)==true)
            {
                clearKeyBuffer(200);

                if (areYouSure("CLEAR: Are you sure?"))
                {
                    memset(guess, 0, dims.gs * dims.gs);
                    clearUndoList();
                    if (puzzinfo[current_puzzid-1].state == PUZ_DONE) {
                        puzzinfo[current_puzzid-1].state = PUZ_INPROG;
                    }
                    sprintf(sbuff,"user/%04d.save", current_puzzid);
                    saveBoard(guess, sbuff);
                    writeUserInfo("user/user.txt");

                    pcursor->x = 0;
                    pcursor->y = 0;
                }
                drawScreen(false);
                drawCursor(pcursor);
            }
            break;
        case KEY_L:
        case KEY_l:
            if (getKeyState(KEY_L)==true || getKeyState(KEY_l)==true)
            {
                clearKeyBuffer(200);

                // save state
                sprintf(sbuff,"user/%04d.save", current_puzzid);
                saveBoard(guess, sbuff);
                if (puzzinfo[current_puzzid-1].state != PUZ_DONE) puzzinfo[current_puzzid-1].state = PUZ_INPROG;

                // write ID for resume
                FILE *fid = fopen(".resumeid", "wb");
                if (fid)
                {
                    fputc(current_puzzid, fid);
                    fclose(fid);
                }

                // Call load dialog
                int retcode = loadDialogGUI(current_puzzid);
                resetGameJoystick();
                if (retcode < 0) {
                    printf("Error!\nGOODBYE!\n");
                    return true; // end
                } else if (current_puzzid == 0) {
                    CLS;
                    drawScreen(true);
                }
                clearUndoList();

                bPressed = false;
                holdCount = 0;
                holdDisplayDirty = true;
                pcursor->x = 0;
                pcursor->y = 0;
                drawCursor(pcursor);
            }
            break;

        case KEY_Q:
        case KEY_q:
            if (getKeyState(KEY_Q)==true || getKeyState(KEY_q)==true)
            {
                clearKeyBuffer(200);

                if (areYouSure("QUIT: Are you sure?")) {
                    // save 
                    sprintf(sbuff,"user/%04d.save", current_puzzid);
                    saveBoard(guess, sbuff);
                    if (puzzinfo[current_puzzid-1].state != PUZ_DONE) puzzinfo[current_puzzid-1].state = PUZ_INPROG;

                    // write ID for resume
                    FILE *fid = fopen(".resumeid", "wb");
                    if (fid)
                    {
                        fputc(current_puzzid, fid);
                        fclose(fid);
                    }

                    // rewrite user file
                    writeUserInfo("user/user.txt");
                    
                    endprog = true;
                    sayGoodbye();
                } else {
                    drawScreen(false);
                    drawCursor(pcursor);
                }
            }
            break;

        case KEY_U:
        case KEY_u:
            if (getKeyState(KEY_U)==true || getKeyState(KEY_u)==true)
            {
                undoAction(guess);
            }
            break;

        case KEY_R:
        case KEY_r:
            if (getKeyState(KEY_R)==true || getKeyState(KEY_r)==true)
            {
                replayUndoAction(guess);
            }
            break;

        case KEY_backtick:
            // testing only: Ctrl + backtick
            if (getKeyState(KEY_backtick)==true && (getKeyMods() & KEYMOD_CTRL))
            {
                for (int i=0; i<dims.gs*dims.gs; i++) {
                    guess[i] = grid[i];
                }
                guess[0] = SQ_EMPTY;
                refreshBoard(guess);
                calcCounts(grid, row_counts, col_counts);
                refreshGreyed(guess, row_counts, col_counts);
                refreshCounts(grid, row_counts, col_counts);
            }
            break;
        case KEY_H:
        case KEY_h:
            if (getKeyState(KEY_H)==true || getKeyState(KEY_h)==true)
            {
                clearKeyBuffer(300);

                showHelp(true);
                resetGameJoystick();
                drawCursor(pcursor);
            }
            break;
        case KEY_O:
        case KEY_o:
            if (getKeyState(KEY_O)==true || getKeyState(KEY_o)==true)
            {
                clearKeyBuffer(300);

                showOptions(true);
                resetGameJoystick();
                drawCursor(pcursor);
            }
            break;
        case KEY_S:
        case KEY_s:
            if (getKeyState(KEY_S)==true || getKeyState(KEY_s)==true)
            {
                clearKeyBuffer(300);

                // save 
                sprintf(sbuff,"user/%04d.save", current_puzzid);
                saveBoard(guess, sbuff);
                // write ID
                FILE *fid = fopen(".resumeid", "wb");
                if (fid)
                {
                    fputc(current_puzzid, fid);
                    fclose(fid);
                }
                if (puzzinfo[current_puzzid-1].state != PUZ_DONE) puzzinfo[current_puzzid-1].state = PUZ_INPROG;
            }
            break;

    }
    return endprog;
}

#define JOY_UP    0x01
#define JOY_DOWN  0x02
#define JOY_LEFT  0x04
#define JOY_RIGHT 0x08
#define JOY_B1    0x10
#define JOY_B2    0x20

#define JOY_POLL_MS       10
#define JOY_DEBOUNCE_TICKS 3

#define MENU_KEY_JOY_B1 0xFD
#define MENU_KEY_JOY_B2 0xFE

typedef struct {
    uint8_t raw;
    uint8_t stable;
    uint8_t ticks;
    uint8_t dir;
    int dirTimer;
    bool dirRepeating;
} JOYSTATE;

static JOYSTATE gameJoy;
static JOYSTATE menuJoy;

uint8_t readJoystickInput()
{
    uint16_t buttons = getJoystickButtons();
    uint8_t raw = 0;
    if (joystick1_UP(buttons)) raw |= JOY_UP;
    if (joystick1_DOWN(buttons)) raw |= JOY_DOWN;
    if (joystick1_LEFT(buttons)) raw |= JOY_LEFT;
    if (joystick1_RIGHT(buttons)) raw |= JOY_RIGHT;
    if (joystick1_BUTTON1(buttons)) raw |= JOY_B1;
    if (joystick1_BUTTON2(buttons)) raw |= JOY_B2;
    return raw;
}

uint8_t joystickDirection(uint8_t raw)
{
    if (raw & JOY_UP) return JOY_UP;
    if (raw & JOY_DOWN) return JOY_DOWN;
    if (raw & JOY_LEFT) return JOY_LEFT;
    if (raw & JOY_RIGHT) return JOY_RIGHT;
    return 0;
}

uint8_t updateJoystickDebounce(JOYSTATE* js, uint8_t raw)
{
    if (raw == js->raw) {
        if (js->ticks < JOY_DEBOUNCE_TICKS) {
            js->ticks++;
        }
    } else {
        js->raw = raw;
        js->ticks = 1;
    }
    uint8_t previous = js->stable;
    if (js->ticks >= JOY_DEBOUNCE_TICKS) {
        js->stable = js->raw;
    }
    return previous;
}

void getRepeatTicks(int* delayTicks, int* rateTicks)
{
    if (config.opt_key_repeat < 0) config.opt_key_repeat = 0;
    if (config.opt_key_repeat >= NUM_KEY_REPEAT_PRESETS) {
        config.opt_key_repeat = NUM_KEY_REPEAT_PRESETS - 1;
    }
    const KEYREPEAT* preset = &keyRepeatPresets[config.opt_key_repeat];
    *delayTicks = (preset->delay + JOY_POLL_MS - 1) / JOY_POLL_MS;
    *rateTicks = (preset->rate + JOY_POLL_MS - 1) / JOY_POLL_MS;
    if (*delayTicks < 1) *delayTicks = 1;
    if (*rateTicks < 1) *rateTicks = 1;
}

void resetGameJoystick()
{
    gameJoy.raw = readJoystickInput();
    gameJoy.stable = gameJoy.raw;
    gameJoy.ticks = JOY_DEBOUNCE_TICKS;
    gameJoy.dir = joystickDirection(gameJoy.stable);
    gameJoy.dirTimer = 0;
    gameJoy.dirRepeating = false;
}

void resetMenuJoystick()
{
    menuJoy.raw = readJoystickInput();
    menuJoy.stable = menuJoy.raw;
    menuJoy.ticks = JOY_DEBOUNCE_TICKS;
    menuJoy.dir = joystickDirection(menuJoy.stable);
    menuJoy.dirTimer = 0;
    menuJoy.dirRepeating = false;
}

uint8_t joystickDirToKey(uint8_t dir)
{
    switch (dir) {
        case JOY_UP: return KEY_UP;
        case JOY_DOWN: return KEY_DOWN;
        case JOY_LEFT: return KEY_LEFT;
        case JOY_RIGHT: return KEY_RIGHT;
    }
    return 0;
}

uint8_t pollMenuJoystick()
{
    uint8_t raw = readJoystickInput();
    uint8_t previous = updateJoystickDebounce(&menuJoy, raw);

    if ((menuJoy.stable & JOY_B1) && !(previous & JOY_B1)) {
        return MENU_KEY_JOY_B1;
    }
    if ((menuJoy.stable & JOY_B2) && !(previous & JOY_B2)) {
        return MENU_KEY_JOY_B2;
    }

    uint8_t dir = joystickDirection(menuJoy.stable);
    if (dir != menuJoy.dir) {
        menuJoy.dir = dir;
        menuJoy.dirTimer = 0;
        menuJoy.dirRepeating = false;
        if (dir != 0) return joystickDirToKey(dir);
    } else if (dir != 0) {
        int delayTicks, rateTicks;
        getRepeatTicks(&delayTicks, &rateTicks);
        menuJoy.dirTimer++;
        int threshold = menuJoy.dirRepeating ? rateTicks : delayTicks;
        if (menuJoy.dirTimer >= threshold) {
            menuJoy.dirTimer = 0;
            menuJoy.dirRepeating = true;
            return joystickDirToKey(dir);
        }
    }
    return 0;
}

uint8_t waitMenuInput()
{
    uint8_t vkey;
    for (;;) {
        while ((vkey = doKeyPoll()) != 0) {
            if (getKeyState(vkey)) return vkey;
        }
        uint8_t joyKey = pollMenuJoystick();
        if (joyKey != 0) return joyKey;
        delay(10);
    }
}

void waitForAnyInput()
{
    (void)waitMenuInput();
    clearKeyBuffer(50);
    int quiet = 0;
    while (quiet < 3) {
        if (readJoystickInput() == 0) {
            quiet++;
        } else {
            quiet = 0;
        }
        delay(10);
    }
}

void joystickPressButton(int button, XY* pcursor)
{
    uint8_t old = get_grid(guess, pcursor);
    uint8_t next;

    if (button == 1) {
        if (config.opt_joystick_1button) {
            if (old == SQ_FILL) {
                next = SQ_CROSS;
            } else if (old == SQ_CROSS) {
                next = SQ_EMPTY;
            } else {
                next = SQ_FILL;
            }
        } else {
            next = (old == SQ_FILL) ? SQ_EMPTY : SQ_FILL;
        }
    } else {
        next = (old == SQ_CROSS) ? SQ_EMPTY : SQ_CROSS;
    }

    mark_state_old = old;
    mark_state_new = next;
    joyMarkActive = true;
    joyMarkButton = button;
    doMark(pcursor, next, false);
    holdCount = 1;
}

void joystickReleaseButton(int button)
{
    if (joyMarkButton == button) {
        joyMarkActive = false;
        joyMarkButton = 0;
    }
    holdCount = 0;
}

bool joystickMoveCursor(uint8_t dir, XY* pcursor)
{
    int nx = pcursor->x;
    int ny = pcursor->y;

    switch (dir) {
        case JOY_UP:    ny = stepCursorPos(ny, -1); break;
        case JOY_DOWN:  ny = stepCursorPos(ny, 1);  break;
        case JOY_LEFT:  nx = stepCursorPos(nx, -1); break;
        case JOY_RIGHT: nx = stepCursorPos(nx, 1);  break;
        default: return false;
    }
    if (nx == pcursor->x && ny == pcursor->y) {
        return false;
    }

    cursorClear(pcursor, grid, row_counts, col_counts);
    pcursor->x = nx;
    pcursor->y = ny;
    drawCursor(pcursor);

    if (checkRepeatableActions(pcursor)) {
        holdCount++;
    } else {
        holdCount = 0;
    }
    return true;
}

bool doJoystickActions(XY* pcursor)
{
    uint8_t raw = readJoystickInput();
    uint8_t previous = updateJoystickDebounce(&gameJoy, raw);

    if ((gameJoy.stable & JOY_B1) && !(previous & JOY_B1)) {
        joystickPressButton(1, pcursor);
    } else if ((gameJoy.stable & JOY_B2) && !(previous & JOY_B2)) {
        joystickPressButton(2, pcursor);
    }
    if (!(gameJoy.stable & JOY_B1) && (previous & JOY_B1)) {
        joystickReleaseButton(1);
    }
    if (!(gameJoy.stable & JOY_B2) && (previous & JOY_B2)) {
        joystickReleaseButton(2);
    }

    uint8_t dir = joystickDirection(gameJoy.stable);
    if (dir != gameJoy.dir) {
        gameJoy.dir = dir;
        gameJoy.dirTimer = 0;
        gameJoy.dirRepeating = false;
        if (dir != 0) {
            joystickMoveCursor(dir, pcursor);
        }
    } else if (dir != 0) {
        int delayTicks, rateTicks;
        getRepeatTicks(&delayTicks, &rateTicks);
        gameJoy.dirTimer++;
        int threshold = gameJoy.dirRepeating ? rateTicks : delayTicks;
        if (gameJoy.dirTimer >= threshold) {
            gameJoy.dirTimer = 0;
            gameJoy.dirRepeating = true;
            joystickMoveCursor(dir, pcursor);
        }
    }

    return false;
}

void sayGoodbye()
{
    CLS;
    msgBoxModal(20,11, BRIGHT_RED, BRIGHT_YELLOW);
    TAB(5,4);printf("GOODBYE!");
    vdp_reset_viewports();
    vdp_set_text_viewport(0, dims.scrHeightChars, dims.scrWidthChars, 0);
    TAB(1,36);
}

void drawScreen(bool recalcCounts) 
{
    holdDisplayDirty = true;
    CLS;
    title("Nonograms by Robogeek", 14, 11);
    vdp_select_bitmap(1);
    vdp_draw_bitmap(0,8);
    draw_grid();
    if (recalcCounts) calcCounts(grid, row_counts, col_counts);
    autoCrossBlankLines();
    refreshBoard(guess);
    refreshGreyed(guess, row_counts, col_counts);
    refreshCounts(grid, row_counts, col_counts);
    if (config.opt_show_minimap) viewMini(guess);
    if (config.opt_show_clue) {
        TAB(2,7);setColours(WHITE,BLACK);printf("CLUE: %s",puzzinfo[current_puzzid-1].clue);
    }
}

void drawCursor(XY* pcursor)
{
    cursorDraw(pcursor, grid, row_counts, col_counts);
    drawClueTotals(pcursor);
}

void drawClueTotals(XY* pcursor)
{
    int col = dims.scrWidthChars - 29;
    int width = 12;
    if (col < 1) return;

    if (!config.opt_show_totals) {
        debugPrep(col, 1, width, 1, BLACK);
        return;
    }

    int row_total = 0;
    int q = 0;
    for (int k = 0; k < dims.gs; k++) {
        int count = row_counts[pcursor->y][k] & 0x7F;
        if (count > 0) {
            row_total += count;
            q++;
        }
    }
    if (q > 0) row_total += q - 1;

    int col_total = 0;
    q = 0;
    for (int k = 0; k < dims.gs; k++) {
        int count = col_counts[pcursor->x][k] & 0x7F;
        if (count > 0) {
            col_total += count;
            q++;
        }
    }
    if (q > 0) col_total += q - 1;

    char totalText[20];
    sprintf(totalText, "R:%d C:%d", row_total, col_total);
    int len = strlen(totalText);
    if (len > width) len = width;

    debugPrep(col, 1, width, 1, BRIGHT_CYAN);
    TAB(col + width - len, 1);
    printf("%s", totalText);
}

void showFinalBitmap(int id, int X, int Y, int MS)
{
    char rgb2fname[24] = "data/";
    int buffid = 4;
    int idx = id - 1;
    strcpy(&rgb2fname[5], puzzinfo[idx].fname);
    char *dot = strrchr(rgb2fname, '.');
    if (dot) {
        strcpy(dot, ".rgb2");
    } else {
        strcat(rgb2fname, ".rgb2");
    }
    setColours(BRIGHT_CYAN, BLACK);
    vdp_rectangle(X-1, Y-1, X+MS, Y+MS);
    setColours(BLACK, BLACK);
    vdp_filled_rectangle(X, Y, X+MS-1, Y+MS-1);
    load_bitmap_file(rgb2fname,MS, MS, buffid);
    vdp_move_to(0,0);
    setColours(WHITE, BLACK);
    //printf("FILE: %s\n",rgb2fname);
    vdp_select_bitmap(buffid);
    vdp_draw_bitmap(X, Y);
}

void loadPuzzleGuess(int idx)
{
    if (puzzinfo[idx].state == PUZ_DONE) {
        memcpy(guess, grid, dims.gs * dims.gs);
    } else {
        sprintf(sbuff, "user/%04d.save", puzzinfo[idx].id);
        loadBoard(guess, sbuff);
    }
}

void freePuzzleLayout()
{
    free(puzz_layout);
    puzz_layout = NULL;
    free(puzz_groups);
    puzz_groups = NULL;
    puzz_group_count = 0;
    puzz_scroll = 0;
    puzz_max_scroll = 0;
}

void buildPuzzleLayout(int picgrid_size, int picgrid_w)
{
    freePuzzleLayout();
    puzz_tile_size = picgrid_size;
    puzz_grid_w = picgrid_w;
    if (num_puzz <= 0) return;

    puzz_layout = (PUZZLE_LAYOUT*)calloc(num_puzz, sizeof(PUZZLE_LAYOUT));
    puzz_groups = (PUZZLE_GROUP*)calloc(num_puzz, sizeof(PUZZLE_GROUP));
    if (!puzz_layout || !puzz_groups) {
        freePuzzleLayout();
        return;
    }

    int sizes[32];
    int nSizes = 0;
    for (int idx = 0; idx < num_puzz; idx++) {
        int gs = puzzinfo[idx].gs;
        bool found = false;
        for (int s = 0; s < nSizes; s++) {
            if (sizes[s] == gs) { found = true; break; }
        }
        if (!found && nSizes < 32) sizes[nSizes++] = gs;
    }
    for (int i = 0; i < nSizes; i++) {
        for (int j = i + 1; j < nSizes; j++) {
            if (sizes[j] < sizes[i]) {
                int tmp = sizes[i];
                sizes[i] = sizes[j];
                sizes[j] = tmp;
            }
        }
    }

    int curY = 16;
    int maxBottom = curY;
    for (int s = 0; s < nSizes; s++) {
        int gs = sizes[s];
        int count = 0;
        for (int idx = 0; idx < num_puzz; idx++) {
            if (puzzinfo[idx].gs == gs) count++;
        }
        if (count == 0) continue;

        int rows = (count + picgrid_w - 1) / picgrid_w;
        int headerY = curY;
        int itemsY = headerY + 12;
        int k = 0;
        for (int idx = 0; idx < num_puzz; idx++) {
            if (puzzinfo[idx].gs != gs) continue;
            puzz_layout[idx].x = 8 + (k % picgrid_w) * picgrid_size;
            puzz_layout[idx].y = itemsY + (k / picgrid_w) * picgrid_size;
            k++;
        }

        puzz_groups[puzz_group_count].gs = gs;
        puzz_groups[puzz_group_count].headerY = headerY;
        puzz_groups[puzz_group_count].count = count;
        puzz_group_count++;

        int bottom = itemsY + rows * picgrid_size;
        if (bottom > maxBottom) maxBottom = bottom;
        curY = bottom + 6;
    }

    // Leave room above the bottom help line for the selected clue/description.
    puzz_view_bottom = dims.scrHeightPix - 32;
    puzz_max_scroll = (maxBottom > puzz_view_bottom) ? (maxBottom - puzz_view_bottom) : 0;
}

void ensurePuzzleVisible(int idx)
{
    if (!puzz_layout || idx < 0 || idx >= num_puzz) return;
    int top = 16;
    int bottom = puzz_view_bottom;
    int y0 = puzz_layout[idx].y;
    int y1 = y0 + puzz_tile_size;
    if (y0 - puzz_scroll < top) puzz_scroll = y0 - top;
    if (y1 - puzz_scroll > bottom) puzz_scroll = y1 - bottom;
    if (puzz_scroll < 0) puzz_scroll = 0;
    if (puzz_scroll > puzz_max_scroll) puzz_scroll = puzz_max_scroll;
}

int findPuzzleNeighbor(int idx, int dx, int dy)
{
    if (!puzz_layout || idx < 0 || idx >= num_puzz) return idx;
    int cx = puzz_layout[idx].x;
    int cy = puzz_layout[idx].y;

    if (dx != 0) {
        int best = -1;
        int bestDist = 0;
        for (int i = 0; i < num_puzz; i++) {
            if (i == idx || puzz_layout[i].y != cy) continue;
            int ix = puzz_layout[i].x;
            if (dx < 0 && ix < cx) {
                int d = cx - ix;
                if (best < 0 || d < bestDist) { best = i; bestDist = d; }
            } else if (dx > 0 && ix > cx) {
                int d = ix - cx;
                if (best < 0 || d < bestDist) { best = i; bestDist = d; }
            }
        }
        return (best >= 0) ? best : idx;
    }

    if (dy != 0) {
        int targetY = -1;
        for (int i = 0; i < num_puzz; i++) {
            int iy = puzz_layout[i].y;
            if (dy > 0 && iy > cy) {
                if (targetY < 0 || iy < targetY) targetY = iy;
            } else if (dy < 0 && iy < cy) {
                if (targetY < 0 || iy > targetY) targetY = iy;
            }
        }
        if (targetY < 0) return idx;

        int best = -1;
        int bestDist = 0;
        for (int i = 0; i < num_puzz; i++) {
            if (puzz_layout[i].y != targetY) continue;
            int ix = puzz_layout[i].x;
            int d = (ix > cx) ? (ix - cx) : (cx - ix);
            if (best < 0 || d < bestDist) { best = i; bestDist = d; }
        }
        return (best >= 0) ? best : idx;
    }

    return idx;
}

void showSelectedPuzzleText(int selid)
{
    if (selid < 0 || selid >= num_puzz) return;
    int row = dims.scrHeightChars - 3;
    int y = row * 8;
    vdp_set_graphics_colour(0, BLACK);
    vdp_filled_rectangle(0, y, dims.scrWidthPix - 1, y + 7);

    const char* label;
    const char* text;
    if (puzzinfo[selid].state == PUZ_DONE) {
        label = "Description: ";
        text = puzzinfo[selid].title;
    } else {
        label = "Clue: ";
        text = puzzinfo[selid].clue;
    }

    vdp_write_at_graphics_cursor();
    vdp_move_to(16, y);
    setColours(BRIGHT_CYAN, BLACK);
    printf("%s", label);
    setColours(BRIGHT_WHITE, BLACK);
    printf("%s", text);
}

void displayPuzzleGrid(int fromID, int picgrid_size, int picgrid_w, int picgrid_h)
{
    (void)fromID;
    (void)picgrid_w;
    (void)picgrid_h;
    int qbuffid = 2, rbuffid = 3;
    int qbsize = 40;
    int buffid = 4;
    int C1 = BLUE, C2 = WHITE, MS = 40;

    CLS;
    title("Select a Puzzle", 14, 11);
    TAB(2,dims.scrHeightChars-1);setColours(BRIGHT_YELLOW,BLACK); 
    printf("Arrow keys to move, Return to Select, Space for Info, R to reset, Q to quit");

    load_bitmap_file("data/q2.rgb2", qbsize, qbsize, qbuffid);
    load_bitmap_file("data/r2.rgb2", qbsize, qbsize, rbuffid);

    // Size section headings
    for (int g = 0; g < puzz_group_count; g++) {
        int hy = puzz_groups[g].headerY - puzz_scroll;
        if (hy < 16 || hy + 8 > puzz_view_bottom) continue;
        setColours(BRIGHT_YELLOW, BLACK);
        vdp_write_at_graphics_cursor();
        vdp_move_to(8, hy);
        printf("%dx%d  (%d puzzles)", puzz_groups[g].gs, puzz_groups[g].gs, puzz_groups[g].count);
    }

    // Puzzles, grouped by size in the layout
    for (int idx=0; idx<num_puzz; idx++)
    {
        if (!puzz_layout) break;
        int x = puzz_layout[idx].x;
        int y = puzz_layout[idx].y - puzz_scroll;
        if (y < 16 || y + picgrid_size > puzz_view_bottom) continue;

        switch(puzzinfo[idx].gs)
        {
            case 10:
                C1 = BLUE;
                C2 = WHITE;
                MS = 40;
                break;
            case 15:
                C1 = GREEN;
                C2 = BRIGHT_WHITE;
                MS = 30;
                break;
            case 20:
                C1 = CYAN;
                C2 = BLACK;
                MS = 40;
                break;
            case 25:
                C1 = MAGENTA;
                C2 = BLACK;
                MS = 25;
                break;
        }
        // colour coded background
        setColours(C1, BLACK);
        vdp_filled_rectangle(x+4,y+12,x+picgrid_size-4,y+picgrid_size-4);

        // number above
        setColours(BRIGHT_YELLOW, BLACK);
        vdp_write_at_graphics_cursor();
        vdp_move_to(x+12, y+4); printf("#%03d",puzzinfo[idx].id);

        if (puzzinfo[idx].state == PUZ_DONE)
        {
            showFinalBitmap(puzzinfo[idx].id, x+(picgrid_size-MS)/2, y+8+(picgrid_size-MS)/2, MS);
        } 
        else if (puzzinfo[idx].state == PUZ_INPROG)
        {
            // Recycle bitmap
            vdp_select_bitmap(rbuffid);
            vdp_draw_bitmap(x+(picgrid_size-qbsize)/2, y+8+(picgrid_size-qbsize)/2);
        }
        else // not started puzzle
        {
            // Q? bitmap    
            vdp_select_bitmap(qbuffid);
            vdp_draw_bitmap(x+(picgrid_size-qbsize)/2, y+8+(picgrid_size-qbsize)/2);
        }

        // Size
        setColours(C2, BLACK);
        vdp_write_at_graphics_cursor();
        vdp_move_to(x+4, y+12); printf("%dx%d",puzzinfo[idx].gs, puzzinfo[idx].gs);
    }
}

int loadDialogGUI(int cid)
{
    int selid=0;
    if (num_puzz > 0)
    {
        int picgrid_size = 64;
        int picgrid_w = (int)((dims.scrWidthPix - 16) / picgrid_size);
        int picgrid_h = (int)((dims.scrHeightPix - 32) / picgrid_size);

        buildPuzzleLayout(picgrid_size, picgrid_w);
        puzz_scroll = 0;

        // Interactive GUI - arrow-keys and Enter
        if (cid > 0 && cid <= num_puzz) {
            selid = cid-1;
        }
        ensurePuzzleVisible(selid);

        // Drain menu events before displaying so early key presses aren't lost.
        clear_keys();

        // Display a grid of puzzles grouped by size
        displayPuzzleGrid(0, picgrid_size, picgrid_w, picgrid_h);
        showSelectedPuzzleText(selid);

        int offx,offy;
        bool selected = false;
        int vkey;
        resetMenuJoystick();
        while (!selected)
        {
            if (!puzz_layout) break;
            offx = puzz_layout[selid].x;
            offy = puzz_layout[selid].y - puzz_scroll;
            setColours(BRIGHT_RED,BLACK);
            vdp_rectangle(offx,offy,offx+picgrid_size-1,offy+picgrid_size-1);
            vdp_rectangle(offx+1,offy+1,offx+picgrid_size-2,offy+picgrid_size-2);

            vkey = waitMenuInput();

            setColours(BLACK,BLACK);
            vdp_rectangle(offx,offy,offx+picgrid_size-1,offy+picgrid_size-1);
            vdp_rectangle(offx+1,offy+1,offx+picgrid_size-2,offy+picgrid_size-2);

            switch (vkey) {
                case KEY_DOWN:
                {
                    int oldScroll = puzz_scroll;
                    selid = findPuzzleNeighbor(selid, 0, 1);
                    ensurePuzzleVisible(selid);
                    if (puzz_scroll != oldScroll) {
                        displayPuzzleGrid(0, picgrid_size, picgrid_w, picgrid_h);
                        resetMenuJoystick();
                    }
                    showSelectedPuzzleText(selid);
                    break;
                }
                case KEY_UP:
                {
                    int oldScroll = puzz_scroll;
                    selid = findPuzzleNeighbor(selid, 0, -1);
                    ensurePuzzleVisible(selid);
                    if (puzz_scroll != oldScroll) {
                        displayPuzzleGrid(0, picgrid_size, picgrid_w, picgrid_h);
                        resetMenuJoystick();
                    }
                    showSelectedPuzzleText(selid);
                    break;
                }
                case KEY_LEFT:
                    selid = findPuzzleNeighbor(selid, -1, 0);
                    showSelectedPuzzleText(selid);
                    break;
                case KEY_RIGHT:
                    selid = findPuzzleNeighbor(selid, 1, 0);
                    showSelectedPuzzleText(selid);
                    break;
                case MENU_KEY_JOY_B1:
                case KEY_enter:
                    selected=true;
                    break;
                case MENU_KEY_JOY_B2:
                case KEY_Q:
                case KEY_q:
                    selected=true;
                    selid=-1;
                    break;
                case KEY_space:
                    msgBoxModal(40,14, BRIGHT_YELLOW, BRIGHT_WHITE);
                    TAB(1,2);printf("ID: %d",puzzinfo[selid].id);
                    TAB(1,4);printf("FILE: %s",puzzinfo[selid].fname);
                    TAB(1,6);printf("SIZE: %dx%d",puzzinfo[selid].gs, puzzinfo[selid].gs);
                    TAB(1,8);printf("CLUE: %s",puzzinfo[selid].clue);
                    clearKeyBuffer(300);
                    waitForAnyInput();
                    vdp_reset_viewports();
                    vdp_set_text_viewport(0, dims.scrHeightChars, dims.scrWidthChars, 0);
                    clearKeyStates();
                    CLS;
                    displayPuzzleGrid(0, picgrid_size, picgrid_w, picgrid_h);
                    showSelectedPuzzleText(selid);
                    resetMenuJoystick();
                    break;
                case KEY_O:
                case KEY_o:
                    clearKeyBuffer(300);
                    showOptions(false);
                    clearKeyStates();
                    CLS;
                    displayPuzzleGrid(0, picgrid_size, picgrid_w, picgrid_h);
                    showSelectedPuzzleText(selid);
                    resetMenuJoystick();
                    break;
                case KEY_R:
                case KEY_r:
                    clearKeyBuffer(300);
                    if (areYouSure("RESET this puzzle?"))
                    {
                        int resetId = puzzinfo[selid].id;
                        puzzinfo[selid].state = PUZ_NEW;
                        sprintf(sbuff, "user/%04d.save", resetId);
                        remove(sbuff);
                        writeUserInfo("user/user.txt");
                        if (resetId == current_puzzid) {
                            memset(guess, 0, dims.gs * dims.gs);
                        }
                    }
                    // Drain the Y/N + Return key events so Return cannot
                    // immediately select the puzzle after resetting it.
                    clearKeyBuffer(300);
                    CLS;
                    displayPuzzleGrid(0, picgrid_size, picgrid_w, picgrid_h);
                    showSelectedPuzzleText(selid);
                    resetMenuJoystick();
                    break;
            }
        }
        if (selid < 0)
        {
            // exit load
            clear_keys();
            CLS;
            // don't change current puzzle
            drawScreen(true);
            return 0;   // this returns a puzzle-id (starts at 1, not the index into the array)
                        // 0 means not loaded
        }

        // Drain selection key events before loading/drawing the puzzle.
        // Keys pressed once the board is visible must stay queued for play.
        clear_keys();

        if (strlen(puzzinfo[selid].fname)>0)
        {
            char filename[30];
            strcpy(filename, "data/");
            strcpy(&(filename[5]), puzzinfo[selid].fname);

            current_puzzid = puzzinfo[selid].id;
            int GS = puzzinfo[selid].gs;
            init_dims(GS);
            if (!createGrids(GS))
            {
                printf("\nFailed to create grids\n");
                waitForAnyInput();
                return -1; // Error
            }

            // load the board
            if (!loadBoard(grid, filename))
            {
                printf("\nFailed to load board\n");
                waitForAnyInput();
                return -1; // Error
            }
            // and user saved state (or show the completed puzzle)
            loadPuzzleGuess(selid);
            drawScreen(true);

        } else {
            TAB(1,3);printf("Failed to load\n");
            waitForAnyInput();
            return -1; // Error
        }

    }
    return puzzinfo[selid].id;
}

// Load up the puzzle info file
int loadFileInfo(char* puzzles_fname)
{
    int cnt=0;
    char buff[80]; char* token;
    FILE* fptr = fopen(puzzles_fname, "r");
    if (!fptr) {
        TAB(1,0);printf("can't open %s", puzzles_fname);
    } else {
        //CLS;
        if (!fgets(buff,80,fptr)) {
            fclose(fptr);
            return -1;
        }
        cnt = atoi(buff);

        if (!puzzinfo) {
            puzzinfo = (PUZZINFO*) calloc(cnt, sizeof(PUZZINFO));
            if (!puzzinfo) {
                fclose(fptr);
                return -1;
            }
        }

        for (int i=0; i<cnt; i++) {
            if (!fgets(buff,80,fptr)) continue;

            token = strtok(buff, ","); if (!token) return -1;
            puzzinfo[i].id = atoi(token);

            token = strtok(NULL, ","); if (!token) return -1;
            puzzinfo[i].gs = atoi(token);

            token = strtok(NULL, ","); if (!token) return -1;
            strcpy(puzzinfo[i].fname, token);

            token = strtok(NULL, ","); if (!token) return -1;
            strcpy(puzzinfo[i].title, token);

            token = strtok(NULL, ","); if (!token) return -1;
            strcpy(puzzinfo[i].clue, token);

            //printf("%d: <%d> <%d> <%s> <%s> <%s>\n",i,puzzinfo[i].id,puzzinfo[i].gs,puzzinfo[i].fname,puzzinfo[i].title,puzzinfo[i].clue);
        }
        fclose(fptr);
    }
    return cnt;
}

int loadUserInfo(char* userinfo_fname)
{
    char buff[40]; char* token = NULL;
    FILE* fptr = fopen(userinfo_fname, "r");
    if (fptr) {
        // each line is a puzzle id and a state
        while (fgets(buff,40,fptr))
        {
            token = strtok(buff, ",");
            int id = atoi(token);
            token = strtok(NULL, ",");
            puzzinfo[id-1].state = atoi(token);
        }
        fclose(fptr);
    }
    return 0;
}

int writeUserInfo(char *userinfo_fname)
{
    FILE* fptr = fopen(userinfo_fname, "w");
    if (!fptr) {
        TAB(1,0);printf("can't open %s for write", userinfo_fname);
        return -1;
    } else {
        for (int idx=0; idx<num_puzz; idx++)
        {
            if (puzzinfo[idx].state > 0)
            {
                fprintf(fptr, "%d,%d\n", puzzinfo[idx].id, puzzinfo[idx].state);
            }
        }
        fclose(fptr);
    }
    return 0;
}

void loadOptions(const char *fname)
{
    char buff[48];
    FILE* fptr = fopen(fname, "r");
    if (!fptr) return;
    while (fgets(buff, sizeof(buff), fptr))
    {
        if (strncmp(buff, "auto_grey=", 10) == 0) {
            config.opt_auto_grey = atoi(buff + 10) != 0;
        } else if (strncmp(buff, "auto_complete=", 14) == 0) {
            config.opt_auto_complete = atoi(buff + 14) != 0;
        } else if (strncmp(buff, "toggle_marks=", 13) == 0) {
            config.opt_toggle_marks = atoi(buff + 13) != 0;
        } else if (strncmp(buff, "show_minimap=", 13) == 0) {
            config.opt_show_minimap = atoi(buff + 13) != 0;
        } else if (strncmp(buff, "show_clue=", 10) == 0) {
            config.opt_show_clue = atoi(buff + 10) != 0;
        } else if (strncmp(buff, "show_totals=", 12) == 0) {
            config.opt_show_totals = atoi(buff + 12) != 0;
        } else if (strncmp(buff, "cursor_wrap=", 12) == 0) {
            config.opt_cursor_wrap = atoi(buff + 12) != 0;
        } else if (strncmp(buff, "key_repeat=", 11) == 0) {
            int lvl = atoi(buff + 11);
            if (lvl < 0) lvl = 0;
            if (lvl >= NUM_KEY_REPEAT_PRESETS) lvl = NUM_KEY_REPEAT_PRESETS - 1;
            config.opt_key_repeat = lvl;
        } else if (strncmp(buff, "one_button=", 11) == 0) {
            config.opt_joystick_1button = atoi(buff + 11) != 0;
        }
    }
    fclose(fptr);
}

bool saveOptions(const char *fname)
{
    FILE* fptr = fopen(fname, "w");
    if (!fptr) return false;
    fprintf(fptr, "auto_grey=%d\n", config.opt_auto_grey ? 1 : 0);
    fprintf(fptr, "auto_complete=%d\n", config.opt_auto_complete ? 1 : 0);
    fprintf(fptr, "toggle_marks=%d\n", config.opt_toggle_marks ? 1 : 0);
    fprintf(fptr, "show_minimap=%d\n", config.opt_show_minimap ? 1 : 0);
    fprintf(fptr, "show_clue=%d\n", config.opt_show_clue ? 1 : 0);
    fprintf(fptr, "show_totals=%d\n", config.opt_show_totals ? 1 : 0);
    fprintf(fptr, "cursor_wrap=%d\n", config.opt_cursor_wrap ? 1 : 0);
    fprintf(fptr, "key_repeat=%d\n", config.opt_key_repeat);
    fprintf(fptr, "one_button=%d\n", config.opt_joystick_1button ? 1 : 0);
    fclose(fptr);
    return true;
}

void applyKeyRepeatSetting()
{
    if (config.opt_key_repeat < 0) config.opt_key_repeat = 0;
    if (config.opt_key_repeat >= NUM_KEY_REPEAT_PRESETS) config.opt_key_repeat = NUM_KEY_REPEAT_PRESETS - 1;
    const KEYREPEAT* preset = &keyRepeatPresets[config.opt_key_repeat];
    vdp_keyboard_control(preset->delay, preset->rate, getsysvar_keyled());
}

bool createGrids(int GS)
{ 
    if (GS < 5 || GS > MAX_GS) return false;

    // Initialise a struct to hold dimensioning info
    init_dims(GS);

    clearUndoList();
    free(grid);
    free(guess);
    deleteRowColCounts();

    // Create the grid (to hold solution)
    grid = (uint8_t*) calloc(dims.gs * dims.gs, sizeof(uint8_t));
    if (!grid) {
        return false;
    }
    // Create a grid to hold current in progress guesses
    guess = (uint8_t*) calloc(dims.gs * dims.gs, sizeof(uint8_t));
    if (!guess) {
        return false;
    }
    // Create the arrays of column and row counts
    for (int i=0; i<MAX_GS; i++)
    {
        row_counts[i] = (uint8_t*) calloc(dims.gs, sizeof(uint8_t));
        if (!row_counts[i]) {
            return false;
        }
        col_counts[i] = (uint8_t*) calloc(dims.gs, sizeof(uint8_t));
        if (!col_counts[i]) {
            return false;
        }
    }
    return true;
}

void deleteRowColCounts()
{
    for (int i=0; i<MAX_GS; i++)
    {
        free( row_counts[i] );
        row_counts[i] = NULL;
        free( col_counts[i] );
        col_counts[i] = NULL;
    }
}

bool checkWin()
{
    if (isGridComplete(guess)) {
        if (checkSolution(guess, grid) == true) {
            XY boxSizeChr={30,21};
            XY boxTLpix;
            boxTLpix.x = (dims.scrWidthPix - boxSizeChr.x*8) / 2;
            boxTLpix.y = (dims.scrHeightPix - boxSizeChr.y*8) / 2;
            msgBoxModal(boxSizeChr.x,boxSizeChr.y, BRIGHT_GREEN, BRIGHT_YELLOW);
            TAB(9,4);printf("You did it!!");
            clearKeyBuffer(300);

            puzzinfo[current_puzzid-1].state = PUZ_DONE;
            writeUserInfo("user/user.txt");

            // Display completed bitmap
            int MS = 40;
            if (dims.gs == 15) MS=30;
            if (dims.gs == 25) MS=25;
            showFinalBitmap(current_puzzid, boxTLpix.x+(boxSizeChr.x*8-MS)/2, boxTLpix.y+7*8, MS);

            int txtlen= strlen(puzzinfo[current_puzzid-1].title);
            TAB((boxSizeChr.x-txtlen)/2,14);printf("%s",puzzinfo[current_puzzid-1].title);
            waitForAnyInput();
            resetGameJoystick();
            vdp_reset_viewports();
            vdp_set_text_viewport(0, dims.scrHeightChars, dims.scrWidthChars, 0);
            clearKeyStates();
            drawScreen(false);
            return true;
        }
    }
    return false;
}

// Add undo. Create a new node.  
// Nodes can only be added at the current pointer
// 3 situations:
//   1. No list
//   2. Current is at end (next==NULL)
//   3. Current is in mid list (next != NULL)
bool addUndo(uint8_t x, uint8_t y, uint8_t old_state, uint8_t new_state)
{
    //debugPrep(22,1,20,1,15);printf("save %d,%d %d %d\n", x, y, old_state, new_state);
    // If everything was undone, start a fresh history
    if (ulist && !ulist_current)
    {
        clearUndoList();
    }
    // Type 1 : No list yet
    if (!ulist)
    {
        ulist = (ULENTRY*)malloc(sizeof(ULENTRY));
        if (!ulist)
        {
            vdp_gcol(0,15); vdp_set_text_colour(15);
            printf("malloc error\n");
            waitForAnyInput();
            return false;
        }
        ulist->next = NULL;  // indicates tail
        ulist->prev = NULL;  // indicates head
        ulist->x = x;
        ulist->y = y;
        ulist->old_state = old_state;
        ulist->new_state = new_state;
        ulist->group = currentUndoGroup;

        ulist_current = ulist;
        return true;
    } 

    // maybe bounce?
    if (ulist_current->x == x &&
            ulist_current->y == y &&
            ulist_current->old_state == old_state &&
            ulist_current->new_state == new_state)
    {
        return true;
    }

    // Type 2 : current is at end of list, append
    if (ulist_current->next == NULL)
    {
        // new entry
        ULENTRY* ul = (ULENTRY*)malloc(sizeof(ULENTRY));
        if (!ul) {
            vdp_gcol(0,15); vdp_set_text_colour(15);
            printf("malloc error\n");
            delay(5000);
            clear_keys();
            waitForAnyInput();
            return false;
        }
        ul->prev = ulist_current;
        ul->next = NULL;
        ul->x = x;
        ul->y = y;
        ul->old_state = old_state;
        ul->new_state = new_state;
        ul->group = currentUndoGroup;
        // Move current
        ulist_current->next = ul;
        ulist_current = ul;
        return true;

    }

    // Type 3 : we are somewhere in the middle of the undo list
    if (ulist_current->next != NULL)
    {
        // new entry
        ULENTRY* ul = (ULENTRY*)malloc(sizeof(ULENTRY));
        if (!ul) {
            vdp_gcol(0,15); vdp_set_text_colour(15);
            printf("malloc error\n");
            waitForAnyInput();
            return false;
        }
        ul->prev = ulist_current;
        ul->next = NULL;
        ul->x = x;
        ul->y = y;
        ul->old_state = old_state;
        ul->new_state = new_state;
        ul->group = currentUndoGroup;

        // Delete list forward of current
        deleteList(ulist_current->next);
        ulist_current->next = NULL;

        // move current
        ulist_current->next = ul;
        ulist_current = ul;

        return true;
    }

    return false;
}

bool deleteList(ULENTRY* ulfrom)
{
    ULENTRY* ul = ulfrom;
    // walk to end
    while (ul->next != NULL)
    {
        ul = ul->next;
    }

    while (ul != ulfrom)
    {
        // get a ptr to the entry to be deleted
        ULENTRY* uldelete = ul;
        // go back one
        ul = ul->prev;
        // cut off the delete entry from the list
        ul->next = NULL;
        // and delete
        free(uldelete);
    }
    return true;
}

// Delete the whole undo history and reset the current pointer
void clearUndoList()
{
    if (ulist)
    {
        deleteList(ulist);
        free(ulist);
        ulist = NULL;
        ulist_current = NULL;
    }
}

// move back through undo list, undoing the actions.
// Entries created by one user action (including auto-crosses) share a group.
bool undoAction(uint8_t *g)
{
    if (!ulist) {
        //debugPrep(22,1,20,1,9); printf("no ulist");
        return false;
    }

    if (!ulist_current) {
        //debugPrep(22,1,20,1,9); printf("no ulist_current");
        return false;
    }

    uint16_t group = ulist_current->group;

    while (ulist_current && ulist_current->group == group)
    {
        //debugPrep(22,1,20,1,15); printf("undo %d,%d %d %d\n", ulist_current->x, ulist_current->y, ulist_current->old_state, ulist_current->new_state);

        // redraw to the saved state
        XY upos;
        upos.x = ulist_current->x;
        upos.y = ulist_current->y;
        set_grid(g, &upos, ulist_current->old_state);
        redrawGridSquare(g, &upos);
        updateGreyed(&upos, g, grid, row_counts, col_counts);
        show_row_run(grid, upos.y, row_counts);
        show_column_run(grid, upos.x, col_counts);

        // move the undo current pointer to the previous entry
        ulist_current = ulist_current->prev;
    }
    return true;
}

bool replayUndoAction(uint8_t *g)
{
    ULENTRY *ul;

    if (!ulist) return false;
    if (!ulist_current) {
        // at head
        ul = ulist;
    } else {
        // move the undo current pointer to the next entry
        ul = ulist_current->next;
    }

    // at end of undo list
    if (!ul) {
        //debugPrep(22,1,20,1,11); printf("End of list");
        return true;
    }

    uint16_t group = ul->group;

    while (ul && ul->group == group)
    {
        //debugPrep(22,1,20,1,15); printf("redo %d,%d %d %d\n", ul->x, ul->y, ul->old_state, ul->new_state);

        // redraw the saved state
        XY upos;
        upos.x = ul->x;
        upos.y = ul->y;
        set_grid(g, &upos, ul->new_state);
        redrawGridSquare(g, &upos);
        updateGreyed(&upos, g, grid, row_counts, col_counts);
        show_row_run(grid, upos.y, row_counts);
        show_column_run(grid, upos.x, col_counts);
        // move the current pointer
        ulist_current = ul;
        ul = ul->next;
    }

    return true;
}

void printUndoList()
{
    TAB(1,3);
    ULENTRY* ul = ulist;
    vdp_gcol(0,15);
    vdp_set_text_colour(15);
    while(ul!=NULL)
    {
        printf("%p: %d,%d : %s->%s N:%p P:%p\n", ul,
                ul->x, ul->y,
                ul->old_state==SQ_EMPTY?"BLANK":ul->old_state==SQ_CROSS?"CROSS":"FILL",
                ul->new_state==SQ_EMPTY?"BLANK":ul->new_state==SQ_CROSS?"CROSS":"FILL",
                ul->next, ul->prev);
        ul = ul->next;
    }
    printf("----------------------------\n");
}

void helpLine(int vline, char *keystr, char *descstr)
{
    int cola=32; int colb=40;
    TAB(cola-strlen(keystr), vline); setColours(BRIGHT_YELLOW, BLACK); printf("%s", keystr);
    setColours(WHITE, BLACK);
    for (int i=cola+2; i<colb; i++) { printf("."); }
    TAB(colb, vline); setColours(YELLOW, BLACK); printf("%s", descstr);
}
void helpLine2(int vline, char *keystr, char *descstr, char*descstr2)
{
    int cola=32; int colb=40;
    TAB(cola-strlen(keystr), vline); setColours(BRIGHT_YELLOW, BLACK); printf("%s", keystr);
    setColours(WHITE, BLACK);
    for (int i=cola+2; i<colb; i++) { printf("."); }
    TAB(colb, vline); setColours(YELLOW, BLACK); printf("%s", descstr);
    setColours(WHITE, BLACK); printf(" %s", descstr2);
}

void showHelp(bool bDrawScreen)
{
    CLS;
    int boxWidth = dims.scrWidthChars -2;
    int boxHeight = dims.scrHeightChars -2;
    msgBoxModal(boxWidth, boxHeight, BRIGHT_CYAN, BRIGHT_YELLOW);

    vdp_select_bitmap(0);
    vdp_draw_bitmap((boxWidth*8-bm_width)/2,16);

    //centreTextInWidth("NONOGRAMS HELP", 5, boxWidth);
    //centreTextInWidth("==============", 6, boxWidth);

    setColours(WHITE, BLACK); // WHITE==light grey
    int vline = 9;

    centreTextInWidth("Nonograms are picture logic puzzles", vline++, boxWidth);
    centreTextInWidth("in which cells in a grid must be coloured or left blank", vline++, boxWidth);
    centreTextInWidth("according to numbers at the edges of the grid", vline++, boxWidth);
    centreTextInWidth("to reveal a hidden picture.", vline++, boxWidth); 
    vline++;
    centreTextInWidth("The numbers show how many unbroken lines of", vline++, boxWidth);
    centreTextInWidth("filled-in squares there are in any given", vline++, boxWidth);
    centreTextInWidth("row or column.", vline++, boxWidth);
    vline+=2;

    helpLine(vline, "Arrow keys, Joystick", "Move cursor"); vline+=2;
    helpLine(vline, "Joy B1 / B2", "Fill / cross (toggles)"); vline+=2;
    helpLine2(vline, "<SPACE>, M",  "Fill a square", "Hold+Move to repeat"); vline+=2;
    helpLine2(vline, "<DEL>, D, X", "Clear a square", "Hold+Move to repeat"); vline+=2;
    helpLine2(vline, "1 / 2",       "Place memo mark", "Hold+move to repeat"); vline+=2;
    helpLine(vline, "Z", "Move and count while holding"); vline+=2;
    setColours(WHITE, BLACK); // WHITE==light grey
    centreTextInWidth("(Repeat count in top-right)", vline++, boxWidth);
    vline++;
    vline++;
    helpLine(vline, "C", "Clear grid"); vline+=2;
    helpLine(vline, "K", "Clear memo marks"); vline+=2;
    helpLine(vline, "U / R", "Undo / Redo last operation"); vline+=2;
    helpLine(vline, "L", "Load new puzzle"); vline+=2;
    helpLine(vline, "O", "Options"); vline+=2;
    helpLine2(vline, "S", "Save progress","Also saved on Quit"); vline+=2;
    helpLine(vline, "Q", "Quit"); vline+=2;
    
    setColours(BRIGHT_YELLOW, BLACK);
    centreTextInWidth("Press any key",boxHeight - 4, boxWidth);
    resetMenuJoystick();
    waitForAnyInput();
    vdp_reset_viewports();
    vdp_set_text_viewport(0, dims.scrHeightChars, dims.scrWidthChars, 0);
    CLS;
    if (bDrawScreen) drawScreen(false);
}

void drawOptionLine(int vline, int boxWidth, const char *label, const char *value, bool selected, int valueCol)
{
    int col = (boxWidth - 46) / 2;
    if (col < 1) col = 1;
    TAB(col, vline);
    setColours(selected ? BRIGHT_CYAN : WHITE, BLACK);
    printf("%c ", selected ? '>' : ' ');
    printf("%s", label);
    int len = strlen(label);
    while (len < 28) {
        printf(" ");
        len++;
    }
    setColours(valueCol, BLACK);
    printf("[ %s ]", value);
}

void showJoyStatus(int col, int row, const char *label, bool pressed)
{
    TAB(col, row);
    setColours(WHITE, BLACK);
    printf("%s", label);
    int len = strlen(label);
    while (len < 18) {
        printf(" ");
        len++;
    }
    setColours(pressed ? BRIGHT_GREEN : WHITE, BLACK);
    printf("%s", pressed ? "PRESSED " : "released");
}

void clearTextBand(int row1, int row2)
{
    vdp_gcol(0, BLACK);
    vdp_filled_rectangle(0, row1 * 8, dims.scrWidthPix - 1, (row2 + 1) * 8 - 1);
}

void showJoystickTest()
{
    vdp_reset_viewports();
    vdp_set_text_viewport(0, dims.scrHeightChars, dims.scrWidthChars, 0);
    CLS;
    clearKeyBuffer(200);

    title("Joystick Test", 14, 11);

    setColours(WHITE, BLACK);
    TAB(2, 2);
    printf("Press directions and buttons; 0 bit = pressed (active low).");
    TAB(2, 3);
    setColours(BRIGHT_YELLOW, BLACK);
    printf("Q or ESC: return to options");

    TAB(2, 10);
    setColours(BRIGHT_CYAN, BLACK);
    printf("Joystick 1");
    TAB(2, 18);
    setColours(BRIGHT_CYAN, BLACK);
    printf("Joystick 2");

    if (config.opt_joystick_1button) {
        TAB(2, 25);
        setColours(BRIGHT_YELLOW, BLACK);
        printf("1-button mode: Button 1 cycles empty -> fill -> cross -> empty.");
    }

    bool done = false;
    int lastButtons = -1;
    int lastPortC = -1;
    int lastPortD = -1;
    while (!done) {
        uint8_t vkey;
        while ((vkey = doKeyPoll()) != 0) {
            if (getKeyState(vkey) &&
                    (vkey == KEY_q || vkey == KEY_Q || vkey == KEY_escape)) {
                done = true;
            }
        }
        if (done) break;

        uint16_t buttons = getJoystickButtons();
        uint8_t portc = io_in(0x9E);
        uint8_t portd = io_in(0xA2);

        if ((int)buttons != lastButtons ||
                (int)portc != lastPortC ||
                (int)portd != lastPortD) {
            clearTextBand(5, 7);
            clearTextBand(12, 15);
            clearTextBand(20, 23);

            TAB(2, 5);
            setColours(BRIGHT_YELLOW, BLACK);
            printf("getJoystickButtons(): %5d  bits 15..0: ", (int)buttons);
            for (int i = 15; i >= 0; i--) {
                printf("%u", (buttons >> i) & 1);
            }

            TAB(2, 6);
            setColours(WHITE, BLACK);
            printf("Port C (158): %3d  bits 7..0: ", (int)portc);
            for (int i = 7; i >= 0; i--) {
                printf("%u", (portc >> i) & 1);
            }

            TAB(2, 7);
            setColours(WHITE, BLACK);
            printf("Port D (162): %3d  bits 7..0: ", (int)portd);
            for (int i = 7; i >= 0; i--) {
                printf("%u", (portd >> i) & 1);
            }

            showJoyStatus(4, 12, "Up", joystick1_UP(buttons));
            showJoyStatus(42, 12, "Button 1 (b13/D5)", joystick1_BUTTON1(buttons));
            showJoyStatus(4, 13, "Down", joystick1_DOWN(buttons));
            showJoyStatus(42, 13, "Button 2 (b15/D7)", joystick1_BUTTON2(buttons));
            showJoyStatus(4, 14, "Left", joystick1_LEFT(buttons));
            showJoyStatus(4, 15, "Right", joystick1_RIGHT(buttons));

            showJoyStatus(4, 20, "Up", joystick2_UP(buttons));
            showJoyStatus(42, 20, "Button 1 (b12/D4)", joystick2_BUTTON1(buttons));
            showJoyStatus(4, 21, "Down", joystick2_DOWN(buttons));
            showJoyStatus(42, 21, "Button 2 (b14/D6)", joystick2_BUTTON2(buttons));
            showJoyStatus(4, 22, "Left", joystick2_LEFT(buttons));
            showJoyStatus(4, 23, "Right", joystick2_RIGHT(buttons));

            lastButtons = buttons;
            lastPortC = portc;
            lastPortD = portd;
        }

        delay(50);
    }

    vdp_reset_viewports();
    vdp_set_text_viewport(0, dims.scrHeightChars, dims.scrWidthChars, 0);
    CLS;
    clearKeyBuffer(150);
}

void showOptions(bool bDrawScreen)
{
    CLS;
    int boxWidth = 60;
    int boxHeight = 40;
    if (boxWidth > dims.scrWidthChars - 2) boxWidth = dims.scrWidthChars - 2;
    if (boxHeight > dims.scrHeightChars - 2) boxHeight = dims.scrHeightChars - 2;

    int sel = 0;
    bool done = false;
    clearKeyBuffer(200);
    resetMenuJoystick();
    while (!done) {
        msgBoxModal(boxWidth, boxHeight, BRIGHT_CYAN, BRIGHT_YELLOW);
        setColours(BRIGHT_CYAN, BLACK);
        centreTextInWidth("OPTIONS", 3, boxWidth);
        setColours(WHITE, BLACK);
        centreTextInWidth("Options are saved automatically", 5, boxWidth);

        if (config.opt_key_repeat < 0) config.opt_key_repeat = 0;
        if (config.opt_key_repeat >= NUM_KEY_REPEAT_PRESETS) config.opt_key_repeat = NUM_KEY_REPEAT_PRESETS - 1;

        drawOptionLine(8, boxWidth, "Grey out completed clues",
                config.opt_auto_grey ? "ON" : "OFF", sel == 0,
                config.opt_auto_grey ? BRIGHT_GREEN : BRIGHT_RED);
        drawOptionLine(10, boxWidth, "Auto-cross completed lines",
                config.opt_auto_complete ? "ON" : "OFF", sel == 1,
                config.opt_auto_complete ? BRIGHT_GREEN : BRIGHT_RED);
        drawOptionLine(12, boxWidth, "Toggle marking mode",
                config.opt_toggle_marks ? "ON" : "OFF", sel == 2,
                config.opt_toggle_marks ? BRIGHT_GREEN : BRIGHT_RED);
        drawOptionLine(14, boxWidth, "Show mini-map",
                config.opt_show_minimap ? "ON" : "OFF", sel == 3,
                config.opt_show_minimap ? BRIGHT_GREEN : BRIGHT_RED);
        drawOptionLine(16, boxWidth, "Show clue",
                config.opt_show_clue ? "ON" : "OFF", sel == 4,
                config.opt_show_clue ? BRIGHT_GREEN : BRIGHT_RED);
        drawOptionLine(18, boxWidth, "Show clue totals",
                config.opt_show_totals ? "ON" : "OFF", sel == 5,
                config.opt_show_totals ? BRIGHT_GREEN : BRIGHT_RED);
        drawOptionLine(20, boxWidth, "Cursor wraps at edges",
                config.opt_cursor_wrap ? "ON" : "OFF", sel == 6,
                config.opt_cursor_wrap ? BRIGHT_GREEN : BRIGHT_RED);
        drawOptionLine(22, boxWidth, "Key-repeat speed",
                keyRepeatPresets[config.opt_key_repeat].name, sel == 7,
                BRIGHT_YELLOW);
        drawOptionLine(24, boxWidth, "1-button joystick",
                config.opt_joystick_1button ? "ON" : "OFF", sel == 8,
                config.opt_joystick_1button ? BRIGHT_GREEN : BRIGHT_RED);
        drawOptionLine(26, boxWidth, "Joystick test", "Run", sel == 9,
                BRIGHT_YELLOW);
        drawOptionLine(28, boxWidth, "Close options", "Run", sel == 10,
                BRIGHT_YELLOW);

        const char *desc;
        switch (sel) {
            case 0: desc = "Dims clue numbers once they are satisfied."; break;
            case 1: desc = "Adds crosses to the rest of a finished line."; break;
            case 2: desc = config.opt_toggle_marks ? "Pressing a mark again clears it." : "Mark keys always set; D erases."; break;
            case 3: desc = "Shows a small preview of the board."; break;
            case 4: desc = "Shows the puzzle clue under the logo."; break;
            case 5: desc = config.opt_show_totals ? "Shows row/column clue space totals." : "Hides row/column clue space totals."; break;
            case 6: desc = config.opt_cursor_wrap ? "Moving past an edge wraps around." : "Cursor stops at the grid edges."; break;
            case 7: desc = "How fast a held key repeats."; break;
            case 8: desc = config.opt_joystick_1button ? "Button 1 cycles fill, cross, clear." : "Button 1 fills; Button 2 crosses."; break;
            case 9: desc = "Check joystick directions and button bits."; break;
            default: desc = "Close the options screen."; break;
        }
        setColours(BRIGHT_WHITE, BLACK);
        centreTextInWidth((char*)desc, 30, boxWidth);

        setColours(BRIGHT_YELLOW, BLACK);
        centreTextInWidth("Up/Down: select  Space/Enter: change", 33, boxWidth);
        centreTextInWidth("Left/Right: adjust  Q or ESC: close", 35, boxWidth);

        uint8_t vkey = waitMenuInput();
        int dir = 0;
        switch (vkey) {
            case KEY_UP:
                sel = (sel + 10) % 11;
                break;
            case KEY_DOWN:
                sel = (sel + 1) % 11;
                break;
            case KEY_LEFT:
                dir = -1;
                break;
            case KEY_RIGHT:
                dir = 1;
                break;
            case MENU_KEY_JOY_B1:
            case KEY_space:
            case KEY_enter:
                dir = 1;
                break;
            case MENU_KEY_JOY_B2:
            case KEY_Q:
            case KEY_q:
            case KEY_escape:
                done = true;
                break;
            default:
                break;
        }
        if (dir != 0) {
            if (sel == 9) {
                showJoystickTest();
                resetMenuJoystick();
                continue;
            }
            if (sel == 10) {
                done = true;
                continue;
            }
            switch (sel) {
                case 0: config.opt_auto_grey = !config.opt_auto_grey; break;
                case 1: config.opt_auto_complete = !config.opt_auto_complete; break;
                case 2: config.opt_toggle_marks = !config.opt_toggle_marks; break;
                case 3: config.opt_show_minimap = !config.opt_show_minimap; break;
                case 4: config.opt_show_clue = !config.opt_show_clue; break;
                case 5: config.opt_show_totals = !config.opt_show_totals; break;
                case 6: config.opt_cursor_wrap = !config.opt_cursor_wrap; break;
                case 7:
                    config.opt_key_repeat = (config.opt_key_repeat + dir + NUM_KEY_REPEAT_PRESETS) % NUM_KEY_REPEAT_PRESETS;
                    applyKeyRepeatSetting();
                    break;
                case 8: config.opt_joystick_1button = !config.opt_joystick_1button; break;
            }
            saveOptions("user/options.cfg");
        }
    }
    vdp_reset_viewports();
    vdp_set_text_viewport(0, dims.scrHeightChars, dims.scrWidthChars, 0);
    CLS;
    if (bDrawScreen) drawScreen(false);
}

void debugPrep(int X, int Y, int W, int H, int COL)
{
    vdp_gcol(0,0); vdp_filled_rectangle(X*8,Y*8,(X+W)*8,(Y+H)*8);
    vdp_gcol(0,COL); vdp_set_text_colour(COL);
    TAB(X,Y);
}

void clearMemoMarks()
{
    XY it;
    // Find all memo marks, delete adding to undo as we go
    for(it.y=0;it.y<dims.gs;it.y++)
    {
        for(it.x=0;it.x<dims.gs;it.x++)
        {
            if (get_grid(guess, &it) == SQ_MEMOA || get_grid(guess, &it) == SQ_MEMOB)
            {
                doMark(&it, SQ_EMPTY, true);
            }
        }
    }
}

