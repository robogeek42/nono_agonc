/*
  vim:ts=4
  vim:sw=4
*/
#include "common.h"

extern CONFIG config;
extern DIMS dims;

// Row/column whose clue areas are currently filled blue for the cursor.
static int selected_clue_row = -1;
static int selected_clue_col = -1;


void wait_clock( clock_t ticks )
{
    clock_t ticks_now = clock();

    do {
    } while ( clock() - ticks_now < ticks );
}

void processString(char *str, char *str2)
{
    //printf("\nSTR:%s (%d)\n",str, strlen(str));
    int i=0; int j=0;
    while (i<strlen(str)) {
        //printf("%d, ",str[i]);

        if (str[i]==127) {
            j--;
        } else {
            str2[j] = str[i];
            j++;
        }
        i++;
    }
    str2[j]=0;
    //printf("\n");
    //printf("\nSTR2:%s (%d)\n",str2, strlen(str2));
}

int input_int(int x, int y, const char *msg)
{
	long num;
    char str[64];
    char str2[64];
    char *scanptr;

	TAB(x,y);
	printf("%s:",msg);
	fgets(&str[0], 64, stdin);

    processString(str, str2);
    num = strtol(str2, &scanptr, 0);
	return (int)num;
}

bool input_yn(int x, int y, const char *msg)
{
	bool yn = false;
    char str[32];
    char str2[32];

	TAB(x,y);
	printf("%s:",msg);
	fgets(&str[0], 32, stdin);

    processString(str, str2);

    if (str2[0] == 'y' || str2[0] == 'Y') yn = true;

	return yn;
}

bool checkFilename(char *fname)
{
    if (strlen(fname)==0) return false;
    /*
    char *pdot = strrchr(fname, '.');
    if (pdot) {
        if (strncmp(pdot,".bin",4)==0) {
            printf("Filename cannot end in .bin\n");
            return false;
        }
    }
    if (strncmp(fname,"bin/",4)==0) {
            printf("cannot write to bin/\n");
            return false;
    }
    if (strncmp(fname,"mos/",4)==0) {
            printf("cannot write to mos/\n");
            return false;
    }
    */
    return true;
}
void init_dims(int gs)
{
    int border = 10;
    dims.gs = gs;
    // read the screen dimensions
    dims.scrWidthPix = getsysvar_scrwidth();
    dims.scrHeightPix = getsysvar_scrheight();
    dims.scrWidthChars = getsysvar_scrCols();
    dims.scrHeightChars = getsysvar_scrRows();

    // must leave space for enough 8x8 numbers above grid
    dims.max_nums = ((int) (gs/2)) + 1;

    dims.gheight = dims.scrHeightPix - (8 * dims.max_nums) - border; 

    // if grid height is > 3/4 of the screen, scale it back
    if (dims.gheight > (border + (dims.scrHeightPix * 3) / 4)) {
        dims.gheight = border + ((dims.scrHeightPix * 3) / 4);
    }

    // make it an integer multiple of grid size
    dims.gheight = ((int) dims.gheight / gs)  * gs;

    // easier to make height=width
    dims.gwidth = dims.gheight;// * dims.scrWidthPix / dims.scrHeightPix;

    // finally get offset of grid
    dims.offy = dims.scrHeightPix - dims.gheight - border;
    dims.offx = dims.scrWidthPix - dims.gwidth - border;

    // and scale
    dims.sclx = dims.gwidth / gs;
    dims.scly = dims.gheight / gs;

    if (dims.sclx > 28) {
        dims.sclx = 28;
        dims.scly = 28;
        // recalc width
        dims.gwidth = dims.sclx * gs;
        dims.gheight = dims.scly * gs;
        // recalc offsets
        dims.offy = dims.scrHeightPix - dims.gheight - border;
        dims.offx = dims.scrWidthPix - dims.gwidth - border;
    }

    if (gs == 10) {
        dims.mscl = 4;
    } else {
        dims.mscl = 3;
    }
    dims.moffx = dims.offx - dims.mscl * dims.gs - dims.mscl;
    dims.moffy = dims.offy - dims.mscl * dims.gs - dims.mscl;
}

void init_config()
{
    config.col_gridbg = 15;
    config.col_gridmin = 7;
    config.col_gridmaj = 4;
    config.col_mark = 0;
    config.col_cross = 8;
    config.col_cursor = 9;
    config.col_memoa = 14;
    config.col_memob = 13;
    config.opt_auto_grey = true;
    config.opt_auto_complete = true;
    config.opt_toggle_marks = true;
    config.opt_show_minimap = true;
    config.opt_show_clue = true;
    config.opt_show_totals = true;
    config.opt_cursor_wrap = true;
    config.opt_key_repeat = 1; // normal
    config.opt_joystick_1button = false;
}

void draw_grid() 
{
    // background of whole grid as rect
    vdp_gcol(0, config.col_gridbg);
    vdp_filled_rectangle(dims.offx, dims.offy, dims.offx + dims.gwidth, dims.offy + dims.gheight);

    // Horizontal grid lines
    for (int i=0; i <= dims.gs; i++)
    {
        int y = dims.offy + (i * dims.scly);
        if ((i % 5) == 0) vdp_gcol(0, config.col_gridmaj); else vdp_gcol(0, config.col_gridmin);
        vdp_line(dims.offx, y, dims.offx + dims.gwidth, y);
    }
    // Vertical grid lines
    for (int i=0; i <= dims.gs; i++)
    {
        int x = dims.offx + (i * dims.sclx);
        if ((i % 5) == 0) vdp_gcol(0, config.col_gridmaj); else vdp_gcol(0, config.col_gridmin);
        vdp_line(x, dims.offy, x, dims.offy + dims.gheight);
    }
}


void title(const char *msg, int bar_col, int title_col)
{
    TAB(0,0);
    int w = dims.scrWidthChars;
    int l = strlen(msg) + 2; int cl = (w - l) / 2;
    vdp_set_text_colour(bar_col);
    vdp_set_graphics_colour(0, bar_col);
    for (int i=0;i<cl;i++) { putch(27);putch(0x1C); }
    vdp_set_text_colour(title_col);
    vdp_set_graphics_colour(0, title_col);
    printf(" %s ", msg);
    vdp_set_text_colour(bar_col);
    vdp_set_graphics_colour(0, bar_col);
    for (int i=0;i<w - l - cl;i++) { putch(27);putch(0x1C); }

    vdp_set_text_colour(BRIGHT_WHITE);
    vdp_set_graphics_colour(0, BRIGHT_WHITE);
}

void cursorClear(XY* cursor, uint8_t* grid, uint8_t** row_counts, uint8_t** col_counts)
{
    vdp_move_to(
            dims.offx + (cursor->x * dims.sclx),
            dims.offy + (cursor->y * dims.scly));
    if (cursor->y % 5 == 0) vdp_gcol(0, config.col_gridmaj); else vdp_gcol(0, config.col_gridmin);
    vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, dims.sclx, 0);
    if (cursor->x % 5 == 4) vdp_gcol(0, config.col_gridmaj); else vdp_gcol(0, config.col_gridmin);
    vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, 0, dims.scly);
    if (cursor->y % 5 == 4) vdp_gcol(0, config.col_gridmaj); else vdp_gcol(0, config.col_gridmin);
    vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, -dims.sclx, 0);
    if (cursor->x % 5 == 0) vdp_gcol(0, config.col_gridmaj); else vdp_gcol(0, config.col_gridmin);
    vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, 0, -dims.scly);

    // Restore the previous cursor's row and column clue backgrounds.
    selected_clue_row = -1;
    selected_clue_col = -1;
    show_row_run(grid, cursor->y, row_counts);
    show_column_run(grid, cursor->x, col_counts);
}

void cursorDraw(XY* cursor, uint8_t* grid, uint8_t** row_counts, uint8_t** col_counts)
{
    vdp_gcol(0, config.col_cursor);
    vdp_move_to(dims.offx + cursor->x * dims.sclx, dims.offy + cursor->y * dims.scly);
    vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, dims.sclx, 0);
    vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, 0, dims.scly);
    vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, -dims.sclx, 0);
    vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, 0, -dims.scly);

    // Fill the current row and column clue areas blue and redraw their clues.
    selected_clue_row = cursor->y;
    selected_clue_col = cursor->x;
    show_row_run(grid, cursor->y, row_counts);
    show_column_run(grid, cursor->x, col_counts);
}

void redrawGridSquare(uint8_t* grid, XY* pos)
{
    vdp_move_to(
            dims.offx + (pos->x * dims.sclx) + 1,
            dims.offy + (pos->y * dims.scly) + 1);
    int gap = (dims.sclx * 4) / 5;
    int gap2 = gap*2;
    uint8_t g = get_grid(grid, pos);
    switch (g) {
        case SQ_EMPTY:
            vdp_gcol(0, config.col_gridbg);
            vdp_plot(PLOT_TYPE_RECT_FILL|PLOT_MODE_FG_REL, dims.sclx-2, dims.scly-2);
            break;
        case SQ_CROSS:
            // clear
            vdp_gcol(0, config.col_gridbg);
            vdp_plot(PLOT_TYPE_RECT_FILL|PLOT_MODE_FG_REL, dims.sclx-2, dims.scly-2);
            // move to sart of cross top-left
            vdp_move_to(
                    dims.offx + (pos->x * dims.sclx) + gap,
                    dims.offy + (pos->y * dims.scly) + gap);
            vdp_gcol(0, config.col_mark);
            vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, dims.sclx-gap2, dims.scly-gap2);
            vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_MOVE_REL, 0, 0-(dims.scly-gap2));
            vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, 0-(dims.sclx-gap2), dims.scly-gap2);
            break;
        case SQ_FILL:
            vdp_gcol(0, config.col_mark);
            vdp_plot(PLOT_TYPE_RECT_FILL|PLOT_MODE_FG_REL, dims.sclx-2, dims.scly-2);
            break;
        case SQ_MEMOA:
            // clear
            vdp_gcol(0, config.col_gridbg);
            vdp_plot(PLOT_TYPE_RECT_FILL|PLOT_MODE_FG_REL, dims.sclx-2, dims.scly-2);

            // move to sart of cross top-left
            vdp_move_to(
                    dims.offx + (pos->x * dims.sclx) + gap,
                    dims.offy + (pos->y * dims.scly) + gap);
            vdp_gcol(0, config.col_memoa);
            vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, dims.sclx-gap2, dims.scly-gap2);
            vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, -1, 0);
            vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, 0-(dims.sclx-gap2), 0-(dims.scly-gap2));

            break;
        case SQ_MEMOB:
            // clear
            vdp_gcol(0, config.col_gridbg);
            vdp_plot(PLOT_TYPE_RECT_FILL|PLOT_MODE_FG_REL, dims.sclx-2, dims.scly-2);

            // move to sart of cross top-right
            vdp_move_to(
                    dims.offx + (pos->x * dims.sclx) + gap + (dims.scly-gap2),
                    dims.offy + (pos->y * dims.scly) + gap);
            vdp_gcol(0, config.col_memob);
            vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, 0-(dims.sclx-gap2), dims.scly-gap2);
            vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, 1, 0);
            vdp_plot(PLOT_TYPE_SOLID_ALL|PLOT_MODE_FG_REL, (dims.sclx-gap2), 0-(dims.scly-gap2));
            break;
    }
    // Mini map
    if (config.opt_show_minimap) {
        vdp_gcol(0, g==SQ_FILL ? config.col_mark : config.col_gridbg);
        vdp_filled_rectangle(
                dims.moffx + pos->x * dims.mscl,
                dims.moffy + pos->y * dims.mscl,
                dims.moffx + pos->x * dims.mscl + dims.mscl - 1,
                dims.moffy + pos->y * dims.mscl + dims.mscl - 1);
    }
}

// Access functions to grid arrays
void set_grid(uint8_t* grid, XY* pos, uint8_t val)
{
    grid[pos->x + (pos->y * dims.gs)] = val;
}
uint8_t get_grid(uint8_t* grid, XY* pos)
{
    return grid[pos->x + (pos->y * dims.gs)];
}


// Calculate column runs and display
bool calc_column_run(uint8_t* grid, int col, uint8_t** col_counts)
{
    XY p;
    p.x = col;
    uint8_t* counts = col_counts[col]; 
    
    // check all columns are set
    // this check assumes this is a set of counts for a complete grid (the target)
    for (p.y=0;p.y<dims.gs;p.y++) {
        if (get_grid(grid, &p)==SQ_EMPTY) return false;
    }

    // zero out the counts array
    for (int i=0; i<dims.gs; i++) counts[i] = 0;

    // start from bottom and count
    int run = 0;
    int num_runs = 0;
    for (p.y=dims.gs-1; p.y>=0; p.y--) {
        if (get_grid(grid, &p)==SQ_FILL) {
            run++;
            continue;
        }
        if (get_grid(grid, &p)==SQ_CROSS && run>0) {
            counts[num_runs] = run;
            run = 0;
            num_runs++;
        }
    }
    if (run > 0) {
        counts[num_runs] = run;
    }
    return true;
}

void show_column_run(uint8_t* grid, int col, uint8_t** col_counts)
{
    uint8_t* counts = col_counts[col];
    
    // set where to draw numbers and set mode to draw text at graph cursor
    int x = dims.offx + (col * dims.sclx) + (dims.sclx - 8)/2; 
    int y = dims.offy - 10;
    vdp_write_at_graphics_cursor();

    // reset column
    vdp_set_graphics_colour(0, BLACK);
    vdp_filled_rectangle(
            dims.offx + (col * dims.sclx),
            8,
            dims.offx + (col * dims.sclx) + dims.sclx,
            dims.offy - 2);

    // solid blue highlight for the column selected by the cursor
    if (col == selected_clue_col) {
        vdp_set_graphics_colour(0, config.col_gridmaj);
        vdp_filled_rectangle(
                dims.offx + (col * dims.sclx),
                dims.offy - 8 * dims.max_nums,
                dims.offx + (col * dims.sclx) + dims.sclx - 1,
                dims.offy - 2);
    }
    vdp_set_graphics_colour(0, BRIGHT_WHITE);

    bool selected = (col == selected_clue_col);
    int num_runs = 0;
    for (int n = 0; n < dims.gs; n++) {
        uint8_t count = counts[n] & 0x7F; // bit 8 is if it is greyed out
        uint8_t greyed = config.opt_auto_grey ? (counts[n] & 0x80) : 0;
        if (count > 0) {
            if (count > 9) {
                vdp_set_graphics_colour(0, greyed!=0?(selected?YELLOW:YELLOW):BRIGHT_YELLOW);
                vdp_move_to(x-4, y);
                printf("%d", count);
            } else {
                vdp_set_graphics_colour(0, greyed!=0?(selected?WHITE:BRIGHT_BLACK):BRIGHT_WHITE);
                vdp_move_to(x, y);
                printf("%d", count);
            }
            y -= 8;
            num_runs++;
        } else {
            break;
        }
    }
    if (num_runs == 0) {
            vdp_set_graphics_colour(0, BRIGHT_WHITE);
            vdp_move_to(x, y);
            printf("-");
    }
}

// Calculate row runs for a single row
bool calc_row_run(uint8_t* grid, int row, uint8_t** row_counts)
{
    XY p;
    p.y = row;
    uint8_t* counts = row_counts[row];  // select which set of counts to use
    
    // check all squares are set
    // this check assumes this is a set of counts for a complete grid (the target)
    for (p.x=0; p.x<dims.gs; p.x++) {
        if (get_grid(grid, &p)==SQ_EMPTY) return false;
    }

    // clear counts array
    for (int i=0; i<dims.gs; i++) counts[i] = 0;

    // start from right and count back
    int run = 0;
    int num_runs = 0;
    for ( p.x = dims.gs-1; p.x >= 0; p.x-- ) {
        if (get_grid(grid, &p)==SQ_FILL) {
            run++;
            continue;
        }
        if (get_grid(grid, &p)==SQ_CROSS && run>0) {
            counts[num_runs] = run;
            run = 0;
            num_runs++;
        }
    }
    if (run > 0) {
        counts[num_runs] = run;
        num_runs++;
    } 

    return true;
}
// Show row runs for a single row
void show_row_run(uint8_t* grid, int row, uint8_t** row_counts)
{
    uint8_t* counts = row_counts[row]; // select which set of counts to use
    
    // set where to draw numbers and set mode to draw text at graph cursor
    int x = dims.offx - 10;
    int y = dims.offy + (row * dims.scly) + (dims.scly - 8)/2; 
    vdp_write_at_graphics_cursor();

    // blank row counts area
    vdp_set_graphics_colour(0, BLACK);
    vdp_filled_rectangle(
            8,
            dims.offy + (row * dims.scly),
            dims.offx - 2,
            dims.offy + (row * dims.scly) + dims.scly);

    // solid blue highlight for the row selected by the cursor
    if (row == selected_clue_row) {
        vdp_set_graphics_colour(0, config.col_gridmaj);
        vdp_filled_rectangle(
                dims.offx - 8 * dims.max_nums,
                dims.offy + (row * dims.scly),
                dims.offx - 2,
                dims.offy + (row * dims.scly) + dims.scly - 1);
    }

    bool selected = (row == selected_clue_row);
    bool first = true; // to track no leading comma
    for (int n = 0; n < dims.gs; n++) {
        // bit 8 is set if it is greyed out
        uint8_t count = counts[n] & 0x7F;
        uint8_t greyed = config.opt_auto_grey ? (counts[n] & 0x80) : 0;
        if (count > 0) {
            if (count>9) {
                vdp_set_graphics_colour(0, greyed!=0?(selected?YELLOW:YELLOW):BRIGHT_YELLOW);
                vdp_move_to(x-8, y);
            } else {
                vdp_set_graphics_colour(0, greyed!=0?(selected?WHITE:BRIGHT_BLACK):BRIGHT_WHITE);
                vdp_move_to(x, y);
            }
            if (first) {
                printf("%d",count);
                x -= 16; if (count>9) x -= 8;
                first = false;
            } else {
                x -= 8;
                printf("%d,",count);
                x -= 8; if (count>9) x -= 8;
            }
        } else {
            break;
        }
    }
    if (first) // no filled squares
    {
            vdp_set_graphics_colour(0, BRIGHT_WHITE);
            vdp_move_to(x, y);
            printf("-");
    }
}

#define MAX_LINE 32

// Return the state of cell s in a line, scanning from the edge of the grid
// towards the far side. This order matches the stored clue order, where
// index 0 is the clue nearest the grid edge (rightmost for rows, bottom for
// columns).
static uint8_t lineCell(uint8_t* guess, bool isRow, int line, int s)
{
    XY p;
    if (isRow) {
        p.x = dims.gs - 1 - s;
        p.y = line;
    } else {
        p.x = line;
        p.y = dims.gs - 1 - s;
    }
    return get_grid(guess, &p);
}

// Return whether the current filled/crossed cells can still be completed
// to exactly match the clues in scan order.
static bool lineFeasible(uint8_t* guess, bool isRow, int line, uint8_t* clueLen, int m)
{
    static uint8_t ok[MAX_LINE + 1][MAX_LINE + 1];
    int n = dims.gs;

    for (int k = m; k >= 0; k--) {
        for (int pos = n; pos >= 0; pos--) {
            if (k == m) {
                bool empty = true;
                for (int s = pos; s < n; s++) {
                    if (lineCell(guess, isRow, line, s) == SQ_FILL) {
                        empty = false;
                        break;
                    }
                }
                ok[pos][k] = empty ? 1 : 0;
                continue;
            }

            bool possible = false;
            if (pos < n) {
                uint8_t cell = lineCell(guess, isRow, line, pos);
                // Leave this cell empty if it is not already filled.
                if (cell != SQ_FILL && ok[pos + 1][k]) {
                    possible = true;
                }
                // Start the next clue at this position.
                int len = clueLen[k];
                if (pos + len <= n) {
                    bool canFill = true;
                    for (int s = pos; s < pos + len; s++) {
                        if (lineCell(guess, isRow, line, s) == SQ_CROSS) {
                            canFill = false;
                            break;
                        }
                    }
                    if (canFill) {
                        int after = pos + len;
                        if (after == n) {
                            if (k + 1 == m) possible = true;
                        } else if (lineCell(guess, isRow, line, after) != SQ_FILL &&
                                   ok[after + 1][k + 1]) {
                            possible = true;
                        }
                    }
                }
            }
            ok[pos][k] = possible ? 1 : 0;
        }
    }
    return ok[0][0] != 0;
}

// Recalculate the greyed bits for a single row or column based on the
// player's current guess and the static clue counts in counts[].
static void calcLineGreyed(uint8_t* guess, uint8_t* counts, bool isRow, int line)
{
    static uint8_t runLen[MAX_LINE];
    static uint8_t runStart[MAX_LINE];
    static uint8_t runEnd[MAX_LINE];
    static uint8_t runClosed[MAX_LINE];
    static uint8_t clueLen[MAX_LINE];
    static uint8_t pre[MAX_LINE];
    static uint8_t suf[MAX_LINE];
    static uint8_t dp[MAX_LINE][MAX_LINE];

    int n = dims.gs;

    // Clear the grey bits and gather the clue lengths in order
    int m = 0;
    for (int i = 0; i < n; i++) {
        counts[i] &= 0x7F;
        if (counts[i] > 0) {
            clueLen[m++] = counts[i];
        }
    }
    if (m == 0) return;

    // Find all maximal runs of filled squares in scan order
    int nruns = 0;
    int s = 0;
    while (s < n) {
        if (lineCell(guess, isRow, line, s) == SQ_FILL) {
            int a = s;
            while (s < n && lineCell(guess, isRow, line, s) == SQ_FILL) {
                s++;
            }
            runStart[nruns] = a;
            runEnd[nruns] = s - 1;
            runLen[nruns] = s - a;
            nruns++;
        } else {
            s++;
        }
    }
    if (nruns == 0) return;

    // If the runs exactly match the clues in order, the whole line is
    // satisfied even if the player has not marked the surrounding crosses.
    bool allMatch = (nruns == m);
    if (allMatch) {
        for (int i = 0; i < nruns; i++) {
            if (runLen[i] != clueLen[i]) {
                allMatch = false;
                break;
            }
        }
    }
    if (allMatch) {
        for (int k = 0; k < m; k++) {
            counts[k] |= GREY_BIT;
        }
        return;
    }

    // If the current filled pattern cannot be completed to match the clues,
    // do not claim any clue as completed.
    if (!lineFeasible(guess, isRow, line, clueLen, m)) {
        return;
    }

    // A run is complete only when bounded by the edge or a cross on both sides
    for (int i = 0; i < nruns; i++) {
        bool startClosed = (runStart[i] == 0) ||
            (lineCell(guess, isRow, line, runStart[i] - 1) == SQ_CROSS);
        bool endClosed = (runEnd[i] == n - 1) ||
            (lineCell(guess, isRow, line, runEnd[i] + 1) == SQ_CROSS);
        runClosed[i] = startClosed && endClosed;
    }

    // Minimum cells required before/after clue k for all other clues to fit
    pre[0] = 0;
    for (int k = 1; k < m; k++) {
        pre[k] = pre[k - 1] + clueLen[k - 1] + 1;
    }
    suf[m - 1] = 0;
    for (int k = m - 2; k >= 0; k--) {
        suf[k] = suf[k + 1] + clueLen[k + 1] + 1;
    }

    // Match runs to clues in order, allowing for unfinished runs or clues
    // that have not been started yet. dp[i][k] is the maximum number of
    // matches using runs i.. and clues k..
    for (int k = 0; k <= m; k++) dp[nruns][k] = 0;
    for (int i = 0; i <= nruns; i++) dp[i][m] = 0;
    for (int i = nruns - 1; i >= 0; i--) {
        for (int k = m - 1; k >= 0; k--) {
            uint8_t best = dp[i + 1][k];
            if (dp[i][k + 1] > best) best = dp[i][k + 1];
            if (runLen[i] == clueLen[k] &&
                runStart[i] >= pre[k] &&
                (n - 1 - runEnd[i]) >= suf[k]) {
                uint8_t cand = 1 + dp[i + 1][k + 1];
                if (cand > best) best = cand;
            }
            dp[i][k] = best;
        }
    }

    // Walk the optimal matching and grey out completed clues
    int i = 0;
    int k = 0;
    while (i < nruns && k < m) {
        if (runLen[i] == clueLen[k] &&
            runStart[i] >= pre[k] &&
            (n - 1 - runEnd[i]) >= suf[k] &&
            dp[i][k] == 1 + dp[i + 1][k + 1]) {
            if (runClosed[i]) {
                counts[k] |= GREY_BIT;
            }
            i++;
            k++;
        } else if (dp[i][k] == dp[i][k + 1]) {
            k++;
        } else {
            i++;
        }
    }
}

// Update the greyed state for the row and column containing ploc
void updateGreyed(XY* ploc, uint8_t* guess, uint8_t* grid, uint8_t** row_counts, uint8_t** col_counts)
{
    (void)grid;
    calcLineGreyed(guess, row_counts[ploc->y], true, ploc->y);
    calcLineGreyed(guess, col_counts[ploc->x], false, ploc->x);
}

// Recalculate the greyed state for every row and column
void refreshGreyed(uint8_t* guess, uint8_t** row_counts, uint8_t** col_counts)
{
    for (int y = 0; y < dims.gs; y++) {
        calcLineGreyed(guess, row_counts[y], true, y);
    }
    for (int x = 0; x < dims.gs; x++) {
        calcLineGreyed(guess, col_counts[x], false, x);
    }
}

// A line is complete when it has at least one clue and every clue is greyed
bool isLineComplete(uint8_t* counts)
{
    bool hasClue = false;
    for (int i = 0; i < dims.gs; i++) {
        if ((counts[i] & 0x7F) == 0) continue;
        hasClue = true;
        if (!(counts[i] & GREY_BIT)) return false;
    }
    return hasClue;
}

bool saveBoard(uint8_t *grid, char* fname) 
{
    FILE* fptr = fopen(fname, "wb");
    if (!fptr) return false;
    fputc(dims.gs, fptr);
    for (int i=0; i<dims.gs*dims.gs; i++) { fputc(grid[i], fptr); }
    fclose(fptr);
    return true;
}
bool loadBoard(uint8_t *grid, char* fname) 
{
    FILE* fptr = fopen(fname, "rb");
    if (!fptr) {
        printf("Cannot open %s\n", fname);
        return false;
    }
    int GS = fgetc(fptr);
    if (GS != dims.gs) {
        printf("Incorrect size data\n");
        fclose(fptr);
        return false;
    }
    for (int i=0; i<dims.gs*dims.gs; i++) { grid[i] = fgetc(fptr); }
    fclose(fptr);

    return true;
}

bool isGridComplete(uint8_t* grid)
{
    for (int i=0; i<dims.gs*dims.gs; i++) {
        if (grid[i] == SQ_EMPTY) return false;
    }
    return true;
}

void refreshBoard(uint8_t* grid)
{
    XY pos;
    for (pos.y=0;pos.y<dims.gs;pos.y++) {
        for (pos.x=0;pos.x<dims.gs;pos.x++) {
            redrawGridSquare(grid, &pos);
        }
    }
}

// show (display) current coloumn and row counts
void refreshCounts(uint8_t* grid, uint8_t** row_counts, uint8_t** col_counts)
{
    for (int y=0;y<dims.gs;y++) {
        show_row_run(grid, y, row_counts);
    }
    for (int x=0;x<dims.gs;x++) {
        show_column_run(grid, x, col_counts);
    }
}
void calcCounts(uint8_t* grid, uint8_t** row_counts, uint8_t** col_counts)
{
    for (int y=0;y<dims.gs;y++) {
        calc_row_run(grid, y, row_counts);
    }
    for (int x=0;x<dims.gs;x++) {
        calc_column_run(grid, x, col_counts);
    }
}

void viewMini(uint8_t* grid) 
{
    // Border
    vdp_set_graphics_colour(0, config.col_memoa);
    vdp_rectangle(
            dims.moffx-1,
            dims.moffy-1,
            dims.moffx + dims.mscl * dims.gs + 1,
            dims.moffy + dims.mscl * dims.gs + 1);
    // Clear to BG colour
    vdp_set_graphics_colour(0, config.col_gridbg);
    vdp_filled_rectangle(
            dims.moffx,
            dims.moffy,
            dims.moffx + dims.mscl * dims.gs,
            dims.moffy + dims.mscl * dims.gs);

    // Draw all filled squares
    vdp_set_graphics_colour(0, config.col_mark);
    XY pos;
    for (pos.y=0;pos.y<dims.gs;pos.y++) {
        for (pos.x=0;pos.x<dims.gs;pos.x++) {
            if (get_grid( grid, &pos) == SQ_FILL) {
                vdp_filled_rectangle(
                        dims.moffx + pos.x * dims.mscl,
                        dims.moffy + pos.y * dims.mscl, 
                        dims.moffx + pos.x * dims.mscl + dims.mscl - 1,
                        dims.moffy + pos.y * dims.mscl + dims.mscl - 1);
            }
        }
    }
}

void msgBoxModal(int width_chars, int height_chars, int border_col, int text_col)
{
    XY TLg; XY BRg;
    XY TLc; XY BRc;
    int width_pix = width_chars * 8;
    int height_pix = height_chars * 8;

    // centre viewports in screen
    TLg.x = (dims.scrWidthPix - width_pix) / 2;
    TLg.y = (dims.scrHeightPix - height_pix) / 2;
    BRg.x = TLg.x + width_pix;
    BRg.y = TLg.y + height_pix;

    vdp_set_graphics_fg_colour(0, border_col);
    vdp_set_graphics_bg_colour(0, BLACK);

    // VDU 24, left; bottom; right; top;: Set graphics viewport
    vdp_set_graphics_viewport(TLg.x, BRg.y, BRg.x, TLg.y);
    vdp_clear_graphics();

    // Draw boundary
    vdp_rectangle(TLg.x, TLg.y-1, BRg.x, BRg.y);
    vdp_rectangle(TLg.x+1, TLg.y+0, BRg.x-1, BRg.y-1);
    vdp_rectangle(TLg.x+2, TLg.y+1, BRg.x-2, BRg.y-2);
    vdp_rectangle(TLg.x+4, TLg.y+3, BRg.x-4, BRg.y-4);

    // set text viewport
    TLc.x = 1 + (dims.scrWidthChars - width_chars) / 2;
    TLc.y = 1 + (dims.scrHeightChars - height_chars) / 2;
    BRc.x = TLc.x + width_chars - 3;
    BRc.y = TLc.y + height_chars - 3;

    vdp_set_text_colour(text_col);
    vdp_set_text_bg_colour(BLACK);

    vdp_set_text_viewport(TLc.x, BRc.y, BRc.x, TLc.y);
   
    vdp_clear_screen(); // clear text area
}

void centreText(char *msg, int y)
{
    vdp_cursor_tab( (dims.scrWidthChars - strlen(msg)) / 2, y);
    printf("%s",msg);
}
void centreTextInWidth(char *msg, int y, int width)
{
    vdp_cursor_tab( (width - strlen(msg)) / 2, y);
    printf("%s",msg);
}

void setColours(int fg, int bg)
{
    vdp_set_graphics_colour(0,fg);
    vdp_set_text_colour(fg);
}

bool checkSolution(uint8_t* guess, uint8_t* solution)
{
    for (int i=0; i<dims.gs*dims.gs; i++) {
        if (guess[i] != solution[i]) return false;
    }
    return true;
}

bool areYouSure(const char *msg)
{
    int ml = strlen(msg);
    msgBoxModal(30,14, BRIGHT_YELLOW, BRIGHT_WHITE);

    bool choice = input_yn(4,6, msg);

    vdp_reset_viewports();
    vdp_set_text_viewport(0, dims.scrHeightChars, dims.scrWidthChars, 0);

    return choice;
}

int load_bitmap_file( const char *fname, int width, int height, int bmap_id )
{
	FILE *fp;
	char *buffer;
	int bytes_remain = width * height;

	if ( !(buffer = (char *)malloc( CHUNK_SIZE ) ) ) {
		printf( "Failed to allocate %d bytes for buffer.\n",CHUNK_SIZE );
		return -1;
	}
    fp = fopen( fname, "rb" );
	if ( !fp ) {
		printf( "Error opening file \"%s\". Quitting.\n", fname );
        free(buffer);
		return -1;
	}

	vdp_adv_clear_buffer(0xFA00+bmap_id);

	bytes_remain = width * height;

	while (bytes_remain > 0)
	{
		int size = (bytes_remain>CHUNK_SIZE)?CHUNK_SIZE:bytes_remain;

		vdp_adv_write_block(0xFA00+bmap_id, size);

		if ( fread( buffer, 1, size, fp ) != (size_t)size ) {
            free(buffer);
            fclose(fp);
            return 0;
        }
		mos_puts( buffer, size, 0 );
		//printf(".");

		bytes_remain -= size;
	}
	vdp_adv_consolidate(0xFA00+bmap_id);

	vdp_select_bitmap(bmap_id);
	vdp_adv_bitmap_from_buffer(width, height, 1); // RGBA2
	//printf("\n");
	
	fclose( fp );
	free( buffer );

	return 0;
}

int load_nono_as_rgb2( const char *fname, int bmap_id )
{
	FILE *fp;
	char *buffer;
	int bytes_remain = 0;

	if ( !(buffer = (char *)malloc( CHUNK_SIZE ) ) ) {
		printf( "Failed to allocate %d bytes for buffer.\n",CHUNK_SIZE );
		return -1;
	}

    fp = fopen( fname, "rb" );
	if ( !fp ) {
		printf( "Error opening file \"%s\". Quitting.\n", fname );
        free(buffer);
		return -1;
	}

    uint8_t GS=0;
    if ( fread( &GS, 1, 1, fp ) != 1 ) {
        printf("Error reading file");
        free(buffer);
        return 0;
    }
    //printf("Size %d\n",GS);
	bytes_remain = GS * GS;

	vdp_adv_clear_buffer(0xFA00+bmap_id);

	while (bytes_remain > 0)
	{
		int size = (bytes_remain>CHUNK_SIZE)?CHUNK_SIZE:bytes_remain;

		vdp_adv_write_block(0xFA00+bmap_id, size);

		if ( fread( buffer, 1, size, fp ) != (size_t)size ) {
            fclose(fp);
            free(buffer);
            return 0;
        }
		mos_puts( buffer, size, 0 );
		//printf(".");

		bytes_remain -= size;
	}
	vdp_adv_consolidate(0xFA00+bmap_id);

	vdp_select_bitmap(bmap_id);
	vdp_adv_bitmap_from_buffer(GS, GS, 1); // RGBA2
	//printf("\n");
	
	fclose( fp );
	free( buffer );

	return GS;
}

