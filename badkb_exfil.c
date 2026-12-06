/* ⬡ CK42X · ck42x.com
 * payload bay: authorized Flipper Zero launcher for selected .txt lab payloads
 * gold on black. sting once.
 */

/* SAFETY: does not bypass Flipper firmware USB-mode limits */

#include <furi.h>
#include <gui/gui.h>
#include <gui/view_dispatcher.h>
#include <gui/modules/submenu.h>
#include <gui/modules/popup.h>
#include <gui/modules/widget.h>
#include <storage/storage.h>
#include <dialogs/dialogs.h>
#include <loader/loader.h>
#include <furi_hal.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "payloadbay_cli_launcher.h"

#define TAG "PayloadBay"
#define PAYLOADBAY_CLI_LAUNCHER_PATH EXT_PATH("ck42x-payloads/payloadbay-launcher.txt")
#define PAYLOADBAY_CLI_TEMP_PATH EXT_PATH("apps_data/badkb_exfil/cli_launcher.txt")
#define MAX_PAYLOAD_PATH 256
#define MAX_PAYLOAD_LABEL 64
#define DEFAULT_PAYLOAD_DIR EXT_PATH("ck42x-payloads")
#define MASS_STORAGE_FAP_PATH EXT_PATH("apps/USB/mass_storage.fap")
#define MASS_STORAGE_IMAGE_PATH EXT_PATH("apps_data/mass_storage/payloadbay.img")
#define PAYLOAD_LINE_MAX 384
#define HID_KEY_DELAY_MS 8

typedef enum {
    PayloadBayMenuCli = 0,
    PayloadBayMenuLoadPayload = 1,
    PayloadBayMenuInject = 2,
    PayloadBayMenuExfilDisk = 3,
    PayloadBayMenuLabNotes = 4,
} PayloadBayMenuItem;

typedef struct {
    bool ok;
    bool storage_handoff;
} PayloadBayInjectResult;

static const uint8_t payload_bay_payload_icon_10x10[] = {
    0x7e, 0x00, 0x42, 0x00, 0x5a, 0x00, 0x42, 0x00, 0x5a, 0x00,
    0x42, 0x00, 0x7e, 0x00, 0x18, 0x00, 0x3c, 0x00, 0x18, 0x00,
};

typedef enum {
    PayloadBayViewSubmenu,
    PayloadBayViewPopup,
    PayloadBayViewWidget,
} PayloadBayView;

typedef struct {
    ViewDispatcher* view_dispatcher;
    Gui* gui;
    Submenu* submenu;
    Popup* popup;
    Widget* widget;
    PayloadBayView current_view;
    char payload_path[MAX_PAYLOAD_PATH];
} PayloadBayApp;

typedef struct {
    const char* name;
    uint16_t code;
} PayloadBayKeyName;

static const PayloadBayKeyName payload_bay_key_names[] = {
    {"CTRL", KEY_MOD_LEFT_CTRL},
    {"CONTROL", KEY_MOD_LEFT_CTRL},
    {"SHIFT", KEY_MOD_LEFT_SHIFT},
    {"ALT", KEY_MOD_LEFT_ALT},
    {"GUI", KEY_MOD_LEFT_GUI},
    {"WINDOWS", KEY_MOD_LEFT_GUI},
    {"WIN", KEY_MOD_LEFT_GUI},
    {"ENTER", HID_KEYBOARD_RETURN},
    {"RETURN", HID_KEYBOARD_RETURN},
    {"TAB", HID_KEYBOARD_TAB},
    {"SPACE", HID_KEYBOARD_SPACEBAR},
    {"ESC", HID_KEYBOARD_ESCAPE},
    {"ESCAPE", HID_KEYBOARD_ESCAPE},
    {"BACKSPACE", HID_KEYBOARD_DELETE},
    {"DELETE", HID_KEYBOARD_DELETE_FORWARD},
    {"DEL", HID_KEYBOARD_DELETE_FORWARD},
    {"UP", HID_KEYBOARD_UP_ARROW},
    {"DOWN", HID_KEYBOARD_DOWN_ARROW},
    {"LEFT", HID_KEYBOARD_LEFT_ARROW},
    {"RIGHT", HID_KEYBOARD_RIGHT_ARROW},
    {"HOME", HID_KEYBOARD_HOME},
    {"END", HID_KEYBOARD_END},
    {"PAGEUP", HID_KEYBOARD_PAGE_UP},
    {"PAGEDOWN", HID_KEYBOARD_PAGE_DOWN},
    {"F1", HID_KEYBOARD_F1},
    {"F2", HID_KEYBOARD_F2},
    {"F3", HID_KEYBOARD_F3},
    {"F4", HID_KEYBOARD_F4},
    {"F5", HID_KEYBOARD_F5},
    {"F6", HID_KEYBOARD_F6},
    {"F7", HID_KEYBOARD_F7},
    {"F8", HID_KEYBOARD_F8},
    {"F9", HID_KEYBOARD_F9},
    {"F10", HID_KEYBOARD_F10},
    {"F11", HID_KEYBOARD_F11},
    {"F12", HID_KEYBOARD_F12},
};

static void payload_bay_switch_to_view(PayloadBayApp* app, PayloadBayView view) {
    app->current_view = view;
    view_dispatcher_switch_to_view(app->view_dispatcher, view);
}

static void payload_bay_show_popup(PayloadBayApp* app, const char* header, const char* text) {
    popup_reset(app->popup);
    popup_set_header(app->popup, header, 64, 12, AlignCenter, AlignTop);
    popup_set_text(app->popup, text, 64, 34, AlignCenter, AlignCenter);
    popup_set_timeout(app->popup, 2500);
    popup_enable_timeout(app->popup);
    payload_bay_switch_to_view(app, PayloadBayViewPopup);
}

static void payload_bay_select_next_step(PayloadBayApp* app, PayloadBayMenuItem item) {
    submenu_set_selected_item(app->submenu, item);
}

static bool payload_bay_starts_with(const char* text, const char* prefix) {
    return strncmp(text, prefix, strlen(prefix)) == 0;
}

static void payload_bay_trim_line(char* line) {
    size_t len = strlen(line);
    while(len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' || isspace((unsigned char)line[len - 1]))) {
        line[--len] = '\0';
    }

    char* start = line;
    while(*start && isspace((unsigned char)*start)) start++;
    if(start != line) memmove(line, start, strlen(start) + 1);
}

static void payload_bay_strtoupper(char* text) {
    for(char* cursor = text; *cursor; cursor++) {
        *cursor = (char)toupper((unsigned char)*cursor);
    }
}

static uint16_t payload_bay_keycode_for_token(const char* token) {
    if(strlen(token) == 1) {
        return HID_ASCII_TO_KEY(token[0]);
    }

    char upper[24];
    strlcpy(upper, token, sizeof(upper));
    payload_bay_strtoupper(upper);

    for(size_t i = 0; i < COUNT_OF(payload_bay_key_names); i++) {
        if(strcmp(upper, payload_bay_key_names[i].name) == 0) {
            return payload_bay_key_names[i].code;
        }
    }

    return HID_KEYBOARD_NONE;
}

static void payload_bay_press_keycode(uint16_t keycode) {
    if(keycode == HID_KEYBOARD_NONE) return;
    furi_hal_hid_kb_press(keycode);
    furi_delay_ms(HID_KEY_DELAY_MS);
    furi_hal_hid_kb_release(keycode);
    furi_delay_ms(HID_KEY_DELAY_MS);
}

static void payload_bay_type_string(const char* text) {
    for(const char* cursor = text; *cursor; cursor++) {
        uint16_t keycode = HID_ASCII_TO_KEY(*cursor);
        payload_bay_press_keycode(keycode);
    }
}

static void payload_bay_press_combo(char* command) {
    /* SAFETY: unknown token strings are silently dropped without raising execution faults */
    uint16_t combo = HID_KEYBOARD_NONE;
    char* cursor = command;

    while(*cursor) {
        while(*cursor && isspace((unsigned char)*cursor)) cursor++;
        if(!*cursor) break;

        char* token = cursor;
        while(*cursor && !isspace((unsigned char)*cursor)) cursor++;
        if(*cursor) {
            *cursor = '\0';
            cursor++;
        }

        uint16_t keycode = payload_bay_keycode_for_token(token);
        if(keycode != HID_KEYBOARD_NONE) combo |= keycode;
    }

    payload_bay_press_keycode(combo);
}

static bool payload_bay_read_line(File* file, char* line, size_t line_size) {
    /* INVARIANT: PAYLOAD_LINE_MAX 384 limits input buffer; lines exceeding buffer length split across reads */
    size_t pos = 0;
    char c = '\0';

    while(pos + 1 < line_size) {
        uint16_t read = storage_file_read(file, &c, 1);
        if(read != 1) break;
        line[pos++] = c;
        if(c == '\n') break;
    }

    line[pos] = '\0';
    return pos > 0;
}

static PayloadBayInjectResult payload_bay_execute_payload_file(const char* path) {
    /* WHY: switches USB interface to HID, waits 900ms for host enumeration, and asserts state restore */
    PayloadBayInjectResult result = {false, false};
    Storage* storage = furi_record_open(RECORD_STORAGE);
    File* file = storage_file_alloc(storage);
    bool opened = storage_file_open(file, path, FSAM_READ, FSOM_OPEN_EXISTING);

    if(opened) {
        FuriHalUsbInterface* previous_usb = furi_hal_usb_get_config();
        result.ok = furi_hal_usb_set_config(&usb_hid, NULL);
        if(result.ok) {
            furi_delay_ms(900);
            char line[PAYLOAD_LINE_MAX];
            while(payload_bay_read_line(file, line, sizeof(line))) {
                payload_bay_trim_line(line);
                if(line[0] == '\0') {
                    continue;
                }
                if(payload_bay_starts_with(line, "REM")) {
                    if(strstr(line, "STORAGE-HANDOFF") != NULL) {
                        result.storage_handoff = true;
                    }
                    continue;
                }
                if(payload_bay_starts_with(line, "DELAY ")) {
                    uint32_t delay_ms = (uint32_t)strtoul(line + 6, NULL, 10);
                    if(delay_ms > 60000) delay_ms = 60000;
                    furi_delay_ms(delay_ms);
                } else if(payload_bay_starts_with(line, "STRING ")) {
                    payload_bay_type_string(line + 7);
                } else if(strcmp(line, "ENTER") == 0) {
                    payload_bay_press_keycode(HID_KEYBOARD_RETURN);
                } else {
                    payload_bay_press_combo(line);
                }
            }
            furi_hal_hid_kb_release_all();
            furi_delay_ms(250);
            furi_check(furi_hal_usb_set_config(previous_usb, NULL));
        }
    }

    storage_file_close(file);
    storage_file_free(file);
    furi_record_close(RECORD_STORAGE);
    return result;
}

static bool payload_bay_write_text_file(const char* payload, const char* path) {
    Storage* storage = furi_record_open(RECORD_STORAGE);
    storage_common_mkdir(storage, EXT_PATH("apps_data/badkb_exfil"));
    File* file = storage_file_alloc(storage);
    bool ok = storage_file_open(file, path, FSAM_WRITE, FSOM_CREATE_ALWAYS);

    if(ok) {
        size_t len = strlen(payload);
        ok = storage_file_write(file, payload, len) == len;
        storage_file_close(file);
    }

    storage_file_free(file);
    furi_record_close(RECORD_STORAGE);
    return ok;
}

static bool payload_bay_prepare_cli_launcher_path(char* path, size_t path_size) {
    Storage* storage = furi_record_open(RECORD_STORAGE);
    bool exists = storage_file_exists(storage, PAYLOADBAY_CLI_LAUNCHER_PATH);
    furi_record_close(RECORD_STORAGE);

    if(exists) {
        strlcpy(path, PAYLOADBAY_CLI_LAUNCHER_PATH, path_size);
        return true;
    }

    if(!payload_bay_write_text_file(PAYLOADBAY_CLI_LAUNCHER, PAYLOADBAY_CLI_TEMP_PATH)) {
        return false;
    }

    strlcpy(path, PAYLOADBAY_CLI_TEMP_PATH, path_size);
    return true;
}

static void payload_bay_queue_loader(PayloadBayApp* app, const char* appid, const char* args) {
    /* WHY: Loader refuses to start another app while Payload Bay is still running; queue target and exit */
    Loader* loader = furi_record_open(RECORD_LOADER);
    loader_enqueue_launch(loader, appid, args, LoaderDeferredLaunchFlagGui);
    furi_record_close(RECORD_LOADER);

    FURI_LOG_I(TAG, "Queued launch: %s", appid);
    view_dispatcher_stop(app->view_dispatcher);
}

static void payload_bay_ensure_payload_dir(void) {
    Storage* storage = furi_record_open(RECORD_STORAGE);
    FS_Error error = storage_common_mkdir(storage, DEFAULT_PAYLOAD_DIR);
    if(error != FSE_OK && error != FSE_EXIST) {
        FURI_LOG_W(TAG, "Failed to create %s: %s", DEFAULT_PAYLOAD_DIR, storage_error_get_desc(error));
    }
    furi_record_close(RECORD_STORAGE);
}


static bool payload_bay_file_browser_load_item(
    FuriString* path,
    void* context,
    uint8_t** icon,
    FuriString* item_name) {
    /* WHY: enforces .txt suffix and transforms underscores/hyphens into spaces for submenu display */
    UNUSED(context);

    const char* path_cstr = furi_string_get_cstr(path);
    const char* base_name = strrchr(path_cstr, '/');
    base_name = base_name ? base_name + 1 : path_cstr;

    if(base_name[0] == '\0') {
        return false;
    }

    char label[MAX_PAYLOAD_LABEL];
    strlcpy(label, base_name, sizeof(label));
    size_t label_len = strlen(label);
    if(label_len <= 4 || strcmp(&label[label_len - 4], ".txt") != 0) {
        return false;
    }
    label[label_len - 4] = '\0';

    for(char* cursor = label; *cursor; cursor++) {
        if(*cursor == '_' || *cursor == '-') {
            *cursor = ' ';
        }
    }

    furi_string_set(item_name, label);
    memcpy(*icon, payload_bay_payload_icon_10x10, sizeof(payload_bay_payload_icon_10x10));
    return true;
}

static void payload_bay_select_payload(PayloadBayApp* app) {
    payload_bay_ensure_payload_dir();

    DialogsApp* dialogs = furi_record_open(RECORD_DIALOGS);
    FuriString* result_path = furi_string_alloc();
    FuriString* browser_path = furi_string_alloc_set(DEFAULT_PAYLOAD_DIR);
    DialogsFileBrowserOptions options;
    dialog_file_browser_set_basic_options(&options, ".txt", NULL);
    options.base_path = DEFAULT_PAYLOAD_DIR;
    options.skip_assets = true;
    options.hide_dot_files = true;
    options.item_loader_callback = payload_bay_file_browser_load_item;

    if(dialog_file_browser_show(dialogs, result_path, browser_path, &options)) {
        strlcpy(app->payload_path, furi_string_get_cstr(result_path), sizeof(app->payload_path));
        FURI_LOG_I(TAG, "Selected payload: %s", app->payload_path);
        submenu_change_item_label(app->submenu, PayloadBayMenuInject, "3 Inject Loaded");
        payload_bay_select_next_step(app, PayloadBayMenuInject);
        payload_bay_show_popup(app, "Payload Ready", "Inject is selected\npress OK next.");
    }

    furi_string_free(browser_path);
    furi_string_free(result_path);
    furi_record_close(RECORD_DIALOGS);
}

static void payload_bay_show_notes(PayloadBayApp* app) {
    widget_reset(app->widget);
    widget_add_text_box_element(
        app->widget,
        0,
        0,
        128,
        64,
        AlignLeft,
        AlignTop,
        "CK42X Payload Bay\n"
        "AUTHORIZED SYSTEMS ONLY\n\n"
        "1 PayloadBay CLI opens the\n"
        "   host PayloadBay TUI.\n"
        "2 Load Payload opens\n"
        "   /ext/ck42x-payloads/\n"
        "3 Inject runs the selected\n"
        "   .txt via built-in HID.\n"
        "   STORAGE-HANDOFF payloads\n"
        "   auto-open Exfil Disk.\n"
        "4 Exfil Disk exposes\n"
        "   scripts/ on PAYLOADBAY.\n\n"
        "AUTHORIZED LABS ONLY.",
        false);
    payload_bay_switch_to_view(app, PayloadBayViewWidget);
}

static void payload_bay_submenu_callback(void* context, uint32_t index) {
    PayloadBayApp* app = context;

    if(index == PayloadBayMenuCli) {
        char launcher_path[MAX_PAYLOAD_PATH];
        if(!payload_bay_prepare_cli_launcher_path(launcher_path, sizeof(launcher_path))) {
            payload_bay_show_popup(app, "CLI error", "Could not stage\nlauncher payload.");
            return;
        }
        payload_bay_show_popup(app, "PayloadBay CLI", "Opening host TUI on\nauthorized lab PC.");
        furi_delay_ms(900);
        PayloadBayInjectResult result = payload_bay_execute_payload_file(launcher_path);
        if(result.ok) {
            payload_bay_show_popup(app, "CLI sent", "Host should open\nPayloadBay TUI.");
        } else {
            payload_bay_show_popup(app, "CLI failed", "Could not inject\nlauncher payload.");
        }
    } else if(index == PayloadBayMenuLoadPayload) {
        payload_bay_select_payload(app);
    } else if(index == PayloadBayMenuInject) {
        if(app->payload_path[0] == '\0') {
            payload_bay_select_next_step(app, PayloadBayMenuLoadPayload);
            payload_bay_show_popup(app, "No payload", "Load a .txt lab\npayload first.");
        } else {
            payload_bay_show_popup(app, "Injecting", "Stay on authorized\nlab computer.");
            furi_delay_ms(900);
            PayloadBayInjectResult result = payload_bay_execute_payload_file(app->payload_path);
            if(result.ok) {
                submenu_change_item_label(app->submenu, PayloadBayMenuInject, "3 Inject Again");
                if(result.storage_handoff) {
                    payload_bay_show_popup(app, "Injected", "Switching to Exfil Disk...");
                    furi_delay_ms(2000);
                    payload_bay_queue_loader(app, MASS_STORAGE_FAP_PATH, MASS_STORAGE_IMAGE_PATH);
                } else {
                    payload_bay_show_popup(app, "Injected", "Payload finished on\nauthorized lab host.");
                }
            } else {
                payload_bay_select_next_step(app, PayloadBayMenuInject);
                payload_bay_show_popup(app, "Run failed", "Could not open file\nor USB HID locked.");
            }
        }
    } else if(index == PayloadBayMenuExfilDisk) {
        payload_bay_queue_loader(app, MASS_STORAGE_FAP_PATH, MASS_STORAGE_IMAGE_PATH);
    } else if(index == PayloadBayMenuLabNotes) {
        payload_bay_show_notes(app);
    }
}

static void payload_bay_popup_callback(void* context) {
    PayloadBayApp* app = context;
    payload_bay_switch_to_view(app, PayloadBayViewSubmenu);
}

static bool payload_bay_navigation_callback(void* context) {
    PayloadBayApp* app = context;
    if(app->current_view != PayloadBayViewSubmenu) {
        payload_bay_switch_to_view(app, PayloadBayViewSubmenu);
    } else {
        view_dispatcher_stop(app->view_dispatcher);
    }
    return true;
}

static PayloadBayApp* payload_bay_app_alloc(void) {
    PayloadBayApp* app = malloc(sizeof(PayloadBayApp));
    memset(app, 0, sizeof(PayloadBayApp));

    app->view_dispatcher = view_dispatcher_alloc();
    app->submenu = submenu_alloc();
    app->popup = popup_alloc();
    app->widget = widget_alloc();

    view_dispatcher_set_event_callback_context(app->view_dispatcher, app);
    view_dispatcher_set_navigation_event_callback(app->view_dispatcher, payload_bay_navigation_callback);

    submenu_set_header(app->submenu, "CK42X Payload Bay");
    submenu_add_item(app->submenu, "1 PayloadBay CLI", PayloadBayMenuCli, payload_bay_submenu_callback, app);
    submenu_add_item(app->submenu, "2 Load Payload", PayloadBayMenuLoadPayload, payload_bay_submenu_callback, app);
    submenu_add_item(app->submenu, "3 Inject", PayloadBayMenuInject, payload_bay_submenu_callback, app);
    submenu_add_item(app->submenu, "4 Exfil Disk", PayloadBayMenuExfilDisk, payload_bay_submenu_callback, app);
    submenu_add_item(app->submenu, "Lab Notes", PayloadBayMenuLabNotes, payload_bay_submenu_callback, app);
    view_dispatcher_add_view(app->view_dispatcher, PayloadBayViewSubmenu, submenu_get_view(app->submenu));

    popup_set_callback(app->popup, payload_bay_popup_callback);
    popup_set_context(app->popup, app);
    view_dispatcher_add_view(app->view_dispatcher, PayloadBayViewPopup, popup_get_view(app->popup));

    view_dispatcher_add_view(app->view_dispatcher, PayloadBayViewWidget, widget_get_view(app->widget));

    app->gui = furi_record_open(RECORD_GUI);
    view_dispatcher_attach_to_gui(app->view_dispatcher, app->gui, ViewDispatcherTypeFullscreen);

    return app;
}

static void payload_bay_app_free(PayloadBayApp* app) {
    view_dispatcher_remove_view(app->view_dispatcher, PayloadBayViewWidget);
    view_dispatcher_remove_view(app->view_dispatcher, PayloadBayViewPopup);
    view_dispatcher_remove_view(app->view_dispatcher, PayloadBayViewSubmenu);

    widget_free(app->widget);
    popup_free(app->popup);
    submenu_free(app->submenu);
    view_dispatcher_free(app->view_dispatcher);
    furi_record_close(RECORD_GUI);
    free(app);
}

int32_t badkb_exfil_app(void* p) {
    UNUSED(p);

    PayloadBayApp* app = payload_bay_app_alloc();
    payload_bay_switch_to_view(app, PayloadBayViewSubmenu);
    view_dispatcher_run(app->view_dispatcher);
    payload_bay_app_free(app);

    return 0;
}
