// KindleSudokuPlus: native GTK2 Sudoku app for jailbroken Kindle devices.
//
// The app is a port of the KOReader plugin "Sudoku+": the engine, the
// difficulty tiers, the hint system and the save file format are
// reimplementations of the plugin's, so a save written by the plugin can be
// resumed in the app and the other way round.
//
// Interaction is touch only: a tap on the number bar arms a digit, a tap on
// a cell writes it (a value or a pencil mark, depending on the notes mode of
// the tool row).

#include <gtk/gtk.h>

#include <cstdio>
#include <string>

#include "app.h"
#include "oracle.h"
#include "storage/storage.h"
#include "ui/board_view.h"
#include "ui/i18n.h"

namespace {

const char* kAppName = "KindleSudokuPlus";
const char* kAppVersion = "1.0.0";

// The pause between the notice about a generation and the generation itself.
constexpr guint kGenerateDelayMs = 150;

ksp::App* g_app = nullptr;
GtkWidget* g_drawingArea = nullptr;
std::string g_languageArg;
bool g_drewFirstFrame = false;
double g_pressX = 0;
double g_pressY = 0;

gboolean onGenerateDue(gpointer);

// The expose event does not carry a cairo context: the app creates its own
// from the GDK window of the widget, like KindleChess does.
gboolean onDraw(GtkWidget* widget, GdkEventExpose*, gpointer) {
    if (g_app == nullptr || widget->window == nullptr) {
        return TRUE;
    }
    GtkAllocation allocation;
    gtk_widget_get_allocation(widget, &allocation);
    if (allocation.width != g_app->width || allocation.height != g_app->height) {
        appResize(g_app, allocation.width, allocation.height);
    }

    cairo_t* context = gdk_cairo_create(widget->window);
    appDraw(g_app, context);
    cairo_destroy(context);

    if (!g_drewFirstFrame) {
        g_drewFirstFrame = true;
        std::fprintf(stderr, "%s: the first screen is drawn (%dx%d)\n", kAppName, allocation.width,
                     allocation.height);
    }
    return TRUE;
}

gboolean onButtonPress(GtkWidget* widget, GdkEventButton* event, gpointer) {
    if (g_app == nullptr) {
        return TRUE;
    }
    if (event->type == GDK_BUTTON_PRESS) {
        g_pressX = event->x;
        g_pressY = event->y;

        // The action happens on the touch down: the release of a touch
        // screen can arrive late and the app must not depend on its timing.
        appTouch(g_app, static_cast<int>(event->x), static_cast<int>(event->y));
        gtk_widget_queue_draw(widget);
        if (g_app->shouldExit) {
            gtk_main_quit();
            return TRUE;
        }
        if (ksp::appIsGenerating(*g_app)) {
            g_timeout_add(kGenerateDelayMs, onGenerateDue, nullptr);
        }
        return TRUE;
    }
    // The press already acted; the release carries no behaviour.
    return TRUE;
}

gboolean onDelete(GtkWidget*, GdkEvent*, gpointer) {
    if (g_app != nullptr) {
        appSaveGame(*g_app, nullptr);
        ksp::appSaveSettings(*g_app);
    }
    gtk_main_quit();
    return FALSE;
}

int g_renderWidth = 1072;
int g_renderHeight = 1448;

void printUsage() {
    std::printf("Usage: %s [options]\n", kAppName);
    std::printf("  --oracle <mode> <cases-file>  print parity oracle JSON\n");
    std::printf("  --render <file> [screen]       render a screen into a PNG\n");
    std::printf("                                (game, launcher, picker, stats, games,\n");
    std::printf("                                 review, notes, hints or help)\n");
    std::printf("  --render-size WxH              size of the rendered screen\n");
    std::printf("  --version                      print the version and exit\n");
    std::printf("  --help                         print this help and exit\n");
}

// Renders a screen into a PNG file, without a display server. It is the
// screenshot hook of the build: the image shows what the device would draw.
int renderToFile(const std::string& path, const std::string& screen) {
    static ksp::App app;
    appResize(&app, g_renderWidth, g_renderHeight);
    if (!g_languageArg.empty()) {
        // The language flag of the render overrides the settings, so the
        // screenshots come in both languages.
        app.language = g_languageArg == "en" ? ksp::Language::English : ksp::Language::Vietnamese;
        ksp::setLanguage(app.language);
    }
    if (screen == "stats") {
        app.screen = ksp::Screen::Stats;
    } else if (screen == "help") {
        app.screen = ksp::Screen::Help;
    } else if (screen == "picker") {
        std::string error;
        ksp::appStartGame(&app, "easy", &error);
        app.showDifficultyPicker = true;
        app.difficultyIndex = 2;
    } else if (screen == "game") {
        std::string error;
        if (!ksp::appStartGame(&app, "easy", &error)) {
            std::fprintf(stderr, "cannot generate a game: %s\n", error.c_str());
            return 1;
        }
        // A digit placed into the selected cell: the default way to play.
        // Some cells are givens and refuse the digit, so the cells are tried
        // until one accepts it.
        app.armedDigit = 5;
        for (int row = 0; row < 9; ++row) {
            bool placed = false;
            for (int col = 0; col < 9 && !placed; ++col) {
                const ksp::layout::Rect rect = ksp::layout::cellRect(app.gameLayout, row, col);
                ksp::appTouch(&app, rect.x + rect.w / 2, rect.y + rect.h / 2);
                placed = app.game.get(row, col) == 5;
            }
            if (placed) {
                break;
            }
        }
        // The screenshot also shows the selection wash on a filled cell.
        for (int row = 0; row < 9; ++row) {
            bool done = false;
            for (int col = 0; col < 9; ++col) {
                if (app.game.isGiven(row, col)) {
                    app.selectedRow = row;
                    app.selectedCol = col;
                    done = true;
                    break;
                }
            }
            if (done) {
                break;
            }
        }
    } else if (screen == "notes" || screen == "hints") {
        std::string error;
        if (!ksp::appStartGame(&app, "easy", &error)) {
            std::fprintf(stderr, "cannot generate a game: %s\n", error.c_str());
            return 1;
        }
        if (screen == "notes") {
            // The manual notes of the player: the hints off, the notes mode
            // on, a few notes written.
            app.showHints = false;
            app.notesMode = true;
            app.armedDigit = 5;
            appTouch(&app, 300, 200);
            appTouch(&app, 433, 333);
            appTouch(&app, 566, 466);
            app.armedDigit = 7;
            appTouch(&app, 300, 333);
        } else {
            // The hint numbers: the candidates of every empty cell.
            app.showHints = true;
        }
    } else if (screen == "games" || screen == "review") {
        // A touch on the launcher entry of the played games, and for the
        // review a touch on the first row of the list.
        const ksp::layout::Rect entry = ksp::launcherItemRect(app, 4);
        ksp::appTouch(&app, entry.x + entry.w / 2, entry.y + entry.h / 2);
        if (screen == "review") {
            const ksp::layout::Rect row = ksp::gamesRowRect(app, 0);
            ksp::appTouch(&app, row.x + row.w / 2, row.y + row.h / 2);
        }
    }

    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, g_renderWidth, g_renderHeight);
    cairo_t* context = cairo_create(surface);
    ksp::appDraw(&app, context);
    cairo_destroy(context);
    const cairo_status_t status = cairo_surface_write_to_png(surface, path.c_str());
    cairo_surface_destroy(surface);
    if (status != CAIRO_STATUS_SUCCESS) {
        std::fprintf(stderr, "cannot write %s\n", path.c_str());
        return 1;
    }
    return 0;
}

// The messages of GLib and GTK go into the log of the app: on the device
// they are the only hint about a problem.
void onLogMessage(const gchar* domain, GLogLevelFlags level, const gchar* message, gpointer) {
    std::fprintf(stderr, "[%s] %s\n", domain != nullptr ? domain : "glib", message != nullptr ? message : "");
}

// The deferred generation: the screen shows the notice first.
gboolean onGenerateDue(gpointer) {
    if (g_app == nullptr) {
        return FALSE;
    }
    if (ksp::appGenerateDue(g_app)) {
        gtk_widget_queue_draw(g_drawingArea);
    }
    return FALSE;
}

// Reads the screen name from the test hook environment variable so that a
// screenshot run can open a specific screen without touching the device.
void applyTestHook() {
    const char* hook = std::getenv("KINDLESUDOKUPLUS_TEST_OPEN");
    if (hook == nullptr || g_app == nullptr) {
        return;
    }
    const std::string value(hook);
    if (value == "launcher") {
        g_app->screen = ksp::Screen::Launcher;
    } else if (value == "game") {
        std::string error;
        ksp::appStartGame(g_app, "easy", &error);
    }
}

}  // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        const std::string argument(argv[i]);
        if (argument == "--oracle") {
            if (i + 2 >= argc) {
                std::fprintf(stderr, "--oracle needs a mode and a case file\n");
                return 2;
            }
            return ksp::oracle::run(argv[i + 1], argv[i + 2]);
        }
        if (argument == "--render-size") {
            if (i + 1 >= argc || std::sscanf(argv[i + 1], "%dx%d", &g_renderWidth, &g_renderHeight) != 2) {
                std::fprintf(stderr, "--render-size needs a WxH size\n");
                return 2;
            }
            ++i;
            continue;
        }
        if (argument == "--render") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "--render needs a file name\n");
                return 2;
            }
            const std::string screen = (i + 2 < argc) ? argv[i + 2] : std::string("launcher");
            return renderToFile(argv[i + 1], screen);
        }
        if (argument == "--lang") {
            if (i + 1 >= argc || (std::string(argv[i + 1]) != "en" && std::string(argv[i + 1]) != "vi")) {
                std::fprintf(stderr, "--lang needs en or vi\n");
                return 2;
            }
            g_languageArg = std::string(argv[i + 1]);
            ksp::setLanguage(g_languageArg == "en" ? ksp::Language::English : ksp::Language::Vietnamese);
            ++i;
            continue;
        }
        if (argument == "--version") {
            std::printf("%s %s\n", kAppName, kAppVersion);
            return 0;
        }
        if (argument == "--help" || argument == "-h") {
            printUsage();
            return 0;
        }
        std::fprintf(stderr, "unknown option: %s\n", argument.c_str());
        printUsage();
        return 2;
    }

    g_log_set_default_handler(onLogMessage, nullptr);
    gtk_init(&argc, &argv);

    // A diagnostic in the log: where the app stores its data.
    std::fprintf(stderr, "%s %s: the data folder is %s\n", kAppName, kAppVersion,
                 ksp::storage::homeDir().c_str());

    static ksp::App app;
    g_app = &app;
    ksp::appLoadSettings(g_app);
    if (!g_languageArg.empty()) {
        // The language flag of the render and the test runs overrides the
        // settings of the data folder.
        app.language = g_languageArg == "en" ? ksp::Language::English : ksp::Language::Vietnamese;
        ksp::setLanguage(app.language);
    }

    GtkWidget* window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    // The title carries the application id of the device: the Kindle shows the
    // app in its task manager under that name.
    gtk_window_set_title(GTK_WINDOW(window), "L:A_N:application_ID:org.kindle.sudokuplus_PC:T");
    gtk_window_fullscreen(GTK_WINDOW(window));
    gtk_window_set_decorated(GTK_WINDOW(window), FALSE);

    g_drawingArea = gtk_drawing_area_new();
    // A drawing area has no event mask by default: without this the touches
    // never reach the app. The size request gives the window a sensible
    // minimum when the window manager does not make it fullscreen.
    gtk_widget_add_events(g_drawingArea, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK);
    gtk_widget_set_size_request(g_drawingArea, 600, 800);
    gtk_container_add(GTK_CONTAINER(window), g_drawingArea);

    g_signal_connect(g_drawingArea, "expose-event", G_CALLBACK(onDraw), nullptr);
    g_signal_connect(g_drawingArea, "button-press-event", G_CALLBACK(onButtonPress), nullptr);
    g_signal_connect(g_drawingArea, "button-release-event", G_CALLBACK(onButtonPress), nullptr);
    g_signal_connect(window, "delete-event", G_CALLBACK(onDelete), nullptr);
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), nullptr);

    gtk_widget_show_all(window);
    std::fprintf(stderr, "%s: the window is shown\n", kAppName);

    GtkAllocation allocation;
    gtk_widget_get_allocation(g_drawingArea, &allocation);
    appResize(g_app, allocation.width, allocation.height);
    applyTestHook();

    gtk_main();
    return 0;
}
