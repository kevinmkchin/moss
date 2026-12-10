// term: the window's app <-> platform contract. The app (term_app.c) is pure: each frame it reads AppFrameInput
// (input, window state, the server's tabs and the grids it shows, folder listings), fills its DrawList and AppOutput,
// and asks the platform for every side effect (server requests, clipboard, window commands, session file) through
// AppOutput. The window loop and the headless script runner both drive it.
#ifndef TERM_APP_H
#define TERM_APP_H

#include "term_ui.h"
#include "term_files.h"
#include "term_types.h"

// The UI's fonts, made by the platform for the window's DPI (term_font.cpp): Segoe UI, Segoe Fluent Icons.
enum { Font_Ui = 0, Font_UiSmall = 1, Font_UiBold = 2, Font_Icon = 3, Font_IconSmall = 4, Font_Mono = 5, Font_Read = 6, Font_ReadBold = 7, Font_ReadHead = 8, Font_ReadItalic = 9, Font_Count = 10 };

typedef struct AppPlace { String name, path; } AppPlace;
typedef struct AppShell { String name, command; } AppShell;   // another shell for a new tab: its name, its command line
// A picture for the image viewer, decoded (scaled down to fit 4K) and on the GPU; failed: it couldn't be read.
typedef struct AppImage { String path; u64 texture; s32 w, h, full_w, full_h; b32 failed; } AppImage;   // a known folder: Home, Desktop, Documents, ...

// A web tab's page. The platform hosts it in `rect` (window pixels), made when first listed, closed when no longer.
enum { App_MaxWebs = 32 };
typedef struct AppWeb {
    u64 id;                     // the PaneTab's
    Rect rect;
    b32 shown;                  // hidden: kept running, not drawn
    b32 mouse;                  // the mouse is over it (nothing of moss's above)
    String navigate;            // go there (frame arena), empty: stay
    s32 step;                   // -1 back, 1 forward
    b32 reload;
    f32 zoom;                   // the page's zoom factor (0: 1)
    u32 popup;                  // made for this popup (AppWebPopup.id): the page that asked for it gets it as its new window
    s32 answer;                 // its permission asked (AppWebState.ask_kind): 1 allowed, -1 blocked, 0 not yet
} AppWeb;
// A page's state. notices counts its notifications; the last one's title and body come with it.
typedef struct AppWebState {
    u64 id;
    String url, title;
    b32 can_back, can_forward, loading, failed;
    b32 close_requested;        // the page closed itself (window.close())
    u32 notices;
    String notice_title, notice_body;
    u32 ask_kind;               // a permission it asks for and waits on (WebView2's COREWEBVIEW2_PERMISSION_KIND; 0: none)
    String ask_origin;          // who asks: the page's address
} AppWebState;
// A page asked for a new window (window.open, a link with target=_blank): it waits for a web tab made for it.
typedef struct AppWebPopup { u32 id; u64 opener; String url; } AppWebPopup;

typedef struct AppInit {
    String session_text;        // the saved layout, empty when none
    String settings_theme;      // settings.txt `theme`
    f32 font_size_pt;           // settings.txt `font_size`, 0 = default
    String agent_command;       // settings.txt `agent`: what Ctrl+Shift+A starts (empty = claude)
    b32 headless;               // no window: no blink timers
    f32 opacity;                // settings.txt `opacity` (20-100 %, as 0..1): terminals' default backgrounds
    String term_font;           // settings.txt `font`: the terminal font family
    String agents;              // settings.txt `agents` (the server's agent names; empty = its defaults)
    String shells;              // settings.txt `shells`: the user's own, "Name = command line | ..." 
    String sidebar_hide;        // settings.txt `sidebar_hide`: folders (';' between) whose sessions the sidebar leaves out
    b32 hide_hidden;            // settings.txt `hidden_files = off`
    b32 folder_sizes_off;       // settings.txt `folder_sizes = off`
    b32 notifications_off;      // settings.txt `notifications = off`
    b32 vs_env_off;             // settings.txt `vs_env = off`
    String window_name;         // this window's name (`--window`): it shows the tabs the server says are its; empty = the main window
    u8 backdrop;                // settings.txt `backdrop`: 0 none, 1 acrylic, 2 mica
    String settings_text;       // settings.txt whole: its `key.<command> = <keys>` lines change the key bindings
    u8 cursor;                  // settings.txt `cursor`: 0 block, 1 bar, 2 underline (when the program asks for none)
    b32 cursor_blink;           // settings.txt `cursor_blink = on`
    b32 ligatures;              // settings.txt `ligatures = on`
    b32 copy_on_select_off;     // settings.txt `copy_on_select = off`
    b32 dim_unfocused_off;      // settings.txt `dim_unfocused = off`: the panes not in focus aren't darkened
    u8 input_colors_off;        // settings.txt `input_colors`, `input_color_unknown` / `_commands` / `_flags` / `_symbols` = off: a bit each
    b32 claude_chat_off;        // settings.txt `claude_chat = off`: claude tabs show their terminal, not their conversation
    b32 read_aloud;             // settings.txt `read_aloud = on`: a claude's finished reply is read out
    f32 reader_pt;              // settings.txt `reader_size` (the conversation's text, pt; 0 = 10)
    u8 reader_theme;            // settings.txt `reader_theme`: 0 the window's, 1 paper, 2 evening, 3 lichen, 4 moss
    b32 keep_active_off;        // settings.txt `keep_active = off`: Windows' idle timer runs out while moss is in front
    b32 update_check_off;       // settings.txt `update_check = off`: never asks GitHub for a newer moss
    b32 paste_warning_off;      // settings.txt `paste_warning = off`
    b32 win32_input_off;        // settings.txt `win32_input = off`: keys as plain VT even when ConPTY asks for more
    b32 explorer_menu;          // Explorer has "Open in moss" (registered for this user)
    b32 start_with_windows;     // term's server starts at sign-in (the user's Run key)
    b32 good_programmer;        // the global CLAUDE.md has the "Be a good programmer" block
    s32 background_strength;    // settings.txt `background_strength`: how much of the background image shows (percent; 0 = the default 30, -1 = off)
    String environment;         // the window's environment, NAME=value a line (%NAME% in typed paths)
    s32 place_count;            // the known folders, for the go-to box's Places
    AppPlace places[8];
    s32 found_shell_count;      // other shells on this machine (PowerShell, Git Bash, WSL's distros): the new tab menu's
    AppShell found_shells[8];
    String paths_text;          // paths.txt: `recent <path>` (newest first) and `bookmark <path>` lines
    String web_history_text;    // web-history.txt: `<last visit, s> <visits> <url>\t<title>` lines, newest first
    String icon_path;           // moss-icon.png next to moss.exe: the welcome page's icon (empty when it isn't there)
    b32 missing_unix_tools;     // no ls.exe on PATH or with Git for Windows: the welcome page says how to get them
    b32 missing_claude;         // no Claude Code (claude.exe / claude.cmd on PATH, or ~\.local\bin\claude.exe)
    b32 missing_vs;             // no Visual Studio with C++ (its vcvars64.bat): the settings' build tools row says so
} AppInit;

typedef struct AppFrameInput {
    UiInput input;
    s32 client_w, client_h;
    u32 dpi;
    b32 resized, foreground, maximized, focused;   // focused: the window has the keyboard
    b32 fullscreen;             // F11: no window buttons
    u64 now_us;
    u64 dt_us;                  // 0 for the first frame after an idle wait
    s32 window_rect[4];         // restore rect x, y, w, h
    Font *fonts;                // Font_Count of them, for this DPI

    // --- the terminal side (term_client.cpp) ---
    b32 connected;              // attached to the server
    String status;              // why not (or a message to show once), may be empty
    s64 tab_count;
    const TermTab *tabs;        // every tab of the server
    s64 grid_count;
    const TermGrid *grids;      // the tabs the last watch showed, as received
    s32 cell_w, cell_h;         // terminal cell size in pixels at this DPI and font size
    b32 tabs_received;          // the server has sent its tab list since the window connected
    String clipboard_text;      // only when the app asked for it last frame (AppOutput.read_clipboard)
    String pasted_image;        // the clipboard's picture saved as a PNG (AppOutput.save_clipboard_image): its path
    String update_version;      // a newer moss release than this build ("0.2.0"; the update check), not dismissed
    s64 session_count;          // Claude Code's sessions, newest first (while AppOutput.want_sessions)
    const TermSession *sessions;
    String session_hits_text;   // the last search of every transcript (AppOutput.session_search): its text, and its hits
    s64 session_hit_count;
    const TermSessionHit *session_hits;
    String sessions_meta_text;  // sessions.txt (names, pins, archived), at start
    b32 open_request;           // a tab asked for from outside (term -d DIR [-- command]); until AppOutput.open_taken
    String open_cwd, open_command;
    u32 find_tab;               // the last find result: its tab, the matches in its scrollback and screen, the current one (1-based)
    s32 find_count, find_index;
    s64 find_mark_count;        // where the matches are, as a share of the lines (0..65535)
    const u16 *find_marks;
    s64 history_reply_count;    // claudes' histories that came since the last frame (AppOutput.history_asks), in order
    const TermHistoryReply *history_replies;
    s64 mono_font_count;        // the installed monospace font families, sorted (after AppOutput.want_fonts)
    const String *mono_fonts;
    u64 background;             // the background image's texture (settings.txt `background_image`; 0 = none), its size and file
    s32 background_w, background_h;
    String background_path;
    // --- the file browsers ---
    FilesIn files;              // listings and changed folders since the last frame
    s32 utc_offset_minutes;     // local time - UTC (dates)
    u64 wall_time;              // now, UTC FILETIME (100 ns ticks since 1601)
    u32 view_tab;               // `view <file>` was typed in this tab (0: none); view_path is the file or folder
    String view_path;
    s32 image_count;            // the viewer's pictures that are ready (asked with AppOutput.image_wants)
    const AppImage *images;
    String preview_path;        // a browser preview's file as read (AppOutput.preview_want): its first 256 KB, its whole size,
    String preview_text;        // the modified time it was asked with, whether it's binary (a 0 byte in its first 8 KB)
    s64 preview_size;
    u64 preview_stamp;
    b32 preview_binary;
    String accounts_text;       // accounts.txt whole (Claude accounts, their themes, the work folders' rules)
    u32 accounts_version;       // changes whenever accounts_text does (read again on a change)
    String editor;              // the terminal text editor Enter on a text file runs (settings.txt `editor`, else the first found: nvim, vim, ...; empty: none)
    b32 drag_over;              // another program drags files over the window (at the mouse)
    s64 drop_count;             // files it dropped this frame (at the mouse)
    const String *dropped;
    const AppInit *settings;    // settings.txt read again after AppOutput.reset_settings (one frame); else NULL
    s32 web_count;              // the web pages' state (AppOutput.webs)
    const AppWebState *webs;
    s32 web_popup_count;        // new windows pages asked for, oldest first, until a web tab is made for each
    const AppWebPopup *web_popups;
    u64 web_torn_off;           // this web tab went to another window (its page opens there): it goes here
    String open_web;            // a new window's first tab is this web page (`--web URL`); until AppOutput.open_web_taken
    // --- a tab of another moss window dragged over this one, at the mouse: where it would land shows ---
    b32 foreign_drag;
    b32 foreign_drop;           // dropped here this frame: a server tab is on its way (foreign_tab), else a web page
    u32 foreign_tab;
    String foreign_label, foreign_url;
    // --- what the debug overlay shows (Ctrl+Alt+Shift+F12) ---
    struct {
        f32 work_ms_avg, work_ms_max;      // the last 120 frames' work
        u64 frames_drawn, frames_skipped;
        u64 ipc_in, ipc_out;               // bytes from / to the server
        s32 glyphs, atlas_percent;         // terminal glyphs drawn, atlas used
        f32 gpu_ms, gpu_cells_ms;          // a recent frame on the GPU, and its terminal cells
    } debug;
} AppFrameInput;

enum { AppWindow_None = 0, AppWindow_Minimize = 1, AppWindow_ToggleMaximize = 2, AppWindow_Close = 3, AppWindow_Fullscreen = 4, AppWindow_ToggleTopmost = 5 };
enum { App_MaxCaptionClientRects = 64 };

// What the browser asks of the disk (never while its tab is busy).
enum { FileOp_None = 0, FileOp_Delete = 1, FileOp_Rename = 2, FileOp_NewFolder = 3, FileOp_Paste = 4, FileOp_CopyIn = 5,
       FileOp_Properties = 6, FileOp_Restore = 7 };
typedef struct FileOp {
    u32 kind;
    String path;    // Delete: to the Recycle Bin; Rename: the item; NewFolder: the folder made; Paste: where the clipboard's files go;
                    // Properties: the item Windows' Properties show
    String name;    // Rename: the new name; CopyIn: the files that go into path, one a line; Restore: the paths deleted, one a
                    // line (back from the Recycle Bin)
} FileOp;

typedef struct AppOutput {
    DrawList *draw;             // the frame (the app's memory, valid until its next frame)
    u32 clear_color;            // behind everything (transparent where terminals are see-through)
    u32 window_command;         // AppWindow_*
    s32 caption_height;         // title band for WM_NCHITTEST
    s32 resize_border;
    s32 caption_client_rect_count;
    Rect caption_client_rects[App_MaxCaptionClientRects];   // parts of the caption band that are client (tabs, buttons)
    s32 min_width, min_height;
    String window_title;
    b32 keep_animating;
    u64 wake_at_us;             // run a frame by then even if nothing happens (cursor blink); 0 = none
    u8 cursor;                  // Cursor_*

    // --- server requests (frame arena; term_client.cpp sends them) ---
    b32 term_watch_changed;     // send the watch list
    s64 term_watch_count; TermWatch *term_watches;
    TermHistoryAsk history_asks[8];   // claudes' histories to read (AppFrameInput.history_replies)
    s32 history_ask_count;
    u32 account_ok;             // this tab's claude may go on with the account it uses (TermTab_AccountHeld)
    String add_account;         // non-empty: make a Claude account of that name (its config folder, accounts.txt)
    String account_theme_name;  // non-empty: this account's theme in accounts.txt becomes account_theme (empty: none)
    String account_theme;
    s64 input_count;    TermInput *inputs;
    s64 new_tab_count;  TermNewTab *new_tabs;
    s64 close_count;    u32 *closes;
    s64 scroll_count;   TermScroll *scrolls;
    u32 focus_tab;              // the tab with the keyboard focus (0 = none); sent when it changes
    f32 term_font_px;           // the terminal font size in pixels the cells should use (the platform makes the glyphs again on change)
    f32 reader_pt;              // the conversation's text size (the platform makes the reader's fonts again on change)
    b32 want_sessions;          // the sessions list is on screen: the server keeps it current
    b32 session_search_set;     String session_search;   // find this in every transcript (empty: stop)
    String sessions_meta_text;  // non-empty: save sessions.txt (the sidebar's names, pins, archived)
    b32 want_fonts;             // list the monospace fonts (AppFrameInput.mono_fonts), once
    b32 find_send;              // the find bar's text (empty: off) for find_tab, and a step (FIND_* flags)
    u32 find_tab, find_flags;
    String find_text;
    String term_font;           // non-empty: switch the terminal font to this family
    // --- file browser requests ---
    s64 file_request_count; FileRequest *file_requests;   // list these folders
    s64 file_watch_count; FileWatch *file_watches;        // exactly these folders are watched (every frame), sizes measured in some
    String open_file;           // open a file with its program (ShellExecute "open")
    s32 image_want_count;       // the viewer's pictures, the shown ones first, then their neighbours (decoded in that order)
    String image_wants[6];
    String preview_want;        // a browser preview wants this file's text (read again when preview_stamp, its modified time,
    u64 preview_stamp;          // changes): AppFrameInput.preview_*
    s64 clipboard_file_count; String *clipboard_files;    // put these files on the clipboard (copy), with their paths as text
    b32 clipboard_files_cut;    // ... as a cut: a paste moves them (Explorer's preferred drop effect)
    s64 file_op_count; FileOp *file_ops;
    s64 drag_file_count; String *drag_files;              // drag these files out of the window (a copy; OLE, modal)
    u32 drop_effect;            // what a drop at the mouse would do: 0 refused, 1 copy into a browser's folder, 2 type the paths

    // --- other side effects ---
    b32 read_clipboard;         // put the clipboard text in the next frame's input
    b32 save_clipboard_image;   // the clipboard's picture, when it has one and no text, as a PNG (AppFrameInput.pasted_image)
    b32 speak_stop;             // stop reading aloud
    String speak_text;          // read this aloud (replaces what's being read)
    b32 clipboard_set;          String clipboard_text;
    String open_url;            // ShellExecute an http(s) link
    b32 update_dismiss;         // not this version: the update notice goes until a newer one
    String open_path;           // a path Ctrl+clicked in a terminal (maybe with :line:col), relative to open_path_cwd
    String open_path_cwd;
    u32 link_tab, link_id;      // an OSC 8 link Ctrl+clicked: the server sends its URI to open (TermClient_TakeLink)
    String session_text;        // non-empty: save the layout
    String paths_text;          // non-empty: save paths.txt (recent folders, bookmarks)
    b32 keep_active;            // keep the user active (Slack and the like stay green) while the window is in front
    String web_history_text;    // non-empty: save web-history.txt (pages web tabs went to)
    b32 set_window_placement;   // the saved window place (first frame after a restored layout)
    s32 placement_rect[4];      // x, y, w, h
    b32 placement_maximized;
    s32 setting_count;          // write these to settings.txt
    String setting_keys[4], setting_values[4];
    u8 backdrop;                // what Windows draws behind see-through parts: 0 nothing, 1 acrylic, 2 Mica
    b32 dark;                   // the theme is dark (the window frame and acrylic's tint follow)
    u8 open_settings;           // 1: open settings.txt, 2: its folder
    b32 choose_background;      // pick a background image (a file dialog; the platform loads it and saves the setting)
    b32 open_taken;             // the outside request's tab was asked for
    u8 explorer_menu;           // 1: add "Open in moss" to Explorer, 2: take it away
    u8 start_with_windows;      // 1: start term's server at sign-in, 2: don't
    u8 good_programmer;         // 1: the principles into the global CLAUDE.md, 2: out of it
    b32 reset_settings;         // settings.txt back to moss's own (the old one kept), read again: AppFrameInput.settings
    String reset_keys;          // these settings.txt keys (spaces between) back to moss's own, read again the same way
    u32 tear_off_tab;           // this tab goes to another window: the one under the mouse (tear_off_drop), else a new one
    b32 tear_off_drop;          // dragged out of the window: where the mouse is decides
    b32 tear_off_last;          // it's the window's only tab: only into another window
    u64 tear_off_web;           // or this web tab goes (its page opens there, at tear_off_url): AppFrameInput.web_torn_off once it did
    String tear_off_url;
    b32 drag_out;               // a tab is dragged outside the window: the moss window under the mouse is told (drag_out_label)
    String drag_out_label;
    b32 open_web_taken;
    s64 open_window_count; String *open_windows;   // windows the main one opens at start: their tabs wait for them
    s32 ime_caret[4];           // the focused terminal's cursor cell (window px x, y, w, h): IME composition goes there
    s32 web_count;              // the web pages there are (closed when no longer listed)
    AppWeb webs[App_MaxWebs];
    u64 web_focus;              // the page with the keyboard (0: the window)
    String notify_title;        // a tray notification (a web page's, the window off or its tab not shown); empty: none
    String notify_body;
    // --- debug ---
    b32 log_profile;            // Ctrl+Alt+Shift+F10
} AppOutput;

typedef struct App App;
App   *App_Create(const AppInit *init);
void   App_Frame(App *app, const AppFrameInput *in, AppOutput *out);
String App_SessionText(App *app);   // the final save at exit (empty: unchanged)
void   App_Destroy(App *app);

// --- for the headless script runner ---
// The centre of the UI target named `label` in the last frame; 0 when none.
b32    App_FindLabel(App *app, String label, s32 *x, s32 *y);
// A pane's terminal rect (window pixels) and its tab, by pane order (0 = first, depth first); 0 when none.
b32    App_PaneRect(App *app, s32 pane, s32 rect[4], u32 *term_id);
// Text dumps for the log: the pane tree, rects, tabs and focus.
String App_DumpLayout(App *app, Arena *arena);
// Runs a bound command by name ("split_right", "theme Nord", ...); 0 when unknown.
b32    App_RunCommandByName(App *app, String line);
// Every command's name, one per line (for `cmd` in scripts).
String App_CommandNames(App *app, Arena *arena);

#endif
