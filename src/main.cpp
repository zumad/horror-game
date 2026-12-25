#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <stdexcept>
#include <string>
#include <utility>

#include <gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <stb_image_write.h>

#include "autoplay.h"
#include "edges.h"
#include "game.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
// Laptops with two graphics chips should use the fast one.
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) DWORD AmdPowerXpressRequestHighPerformance = 1;
}
#endif

namespace {
const char* const kTitle = "What the Water Was Told";

void complain(const std::string& what) {
    std::fprintf(stderr, "%s\n", what.c_str());
#ifdef _WIN32
    MessageBoxA(nullptr, what.c_str(), kTitle, MB_OK | MB_ICONERROR);
#endif
}

std::filesystem::path keptIn() {  // the settings, and how far somebody has come
    namespace fs = std::filesystem;
    fs::path dir;
#ifdef _WIN32
    // In wide characters, and kept that way: a user name with a letter the code page lacks must not stop the game.
    wchar_t base[MAX_PATH];
    if (const DWORD n = GetEnvironmentVariableW(L"APPDATA", base, MAX_PATH); n > 0 && n < MAX_PATH) dir = fs::path(base) / "WhatTheWaterWasTold";
#else
    if (const char* base = std::getenv("APPDATA")) dir = fs::path(base) / "WhatTheWaterWasTold";
    else if (const char* home = std::getenv("HOME")) dir = fs::path(home) / ".config" / "what-the-water-was-told";
#endif
    std::error_code ignored;
    if (!dir.empty()) fs::create_directories(dir, ignored);
    return dir;
}

struct Pressed {
    bool use = false, torch = false, book = false, back = false, older = false, letters = false, up = false, down = false, left = false, right = false, click = false, screen = false;
    int number = 0;
} pressed;

void onKey(GLFWwindow*, int key, int, int action, int mods) {
    if (action != GLFW_PRESS) return;
    if (key == GLFW_KEY_ENTER && (mods & GLFW_MOD_ALT)) pressed.screen = true;
    else if (key == GLFW_KEY_E || key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER || key == GLFW_KEY_SPACE) pressed.use = true;
    if (key == GLFW_KEY_F11) pressed.screen = true;
    if (key == GLFW_KEY_F) pressed.torch = true;
    if (key == GLFW_KEY_TAB) pressed.book = true;
    if (key == GLFW_KEY_ESCAPE) pressed.back = true;
    if (key == GLFW_KEY_Q) pressed.older = true;
    if (key == GLFW_KEY_R) pressed.letters = true;
    if (key == GLFW_KEY_UP || key == GLFW_KEY_W) pressed.up = true;
    if (key == GLFW_KEY_DOWN || key == GLFW_KEY_S) pressed.down = true;
    if (key == GLFW_KEY_LEFT || key == GLFW_KEY_A) pressed.left = true;
    if (key == GLFW_KEY_RIGHT || key == GLFW_KEY_D) pressed.right = true;
    if (key >= GLFW_KEY_1 && key <= GLFW_KEY_9) pressed.number = key - GLFW_KEY_0;
}
void onButton(GLFWwindow*, int button, int action, int) {
    if (action == GLFW_PRESS && button == GLFW_MOUSE_BUTTON_LEFT) pressed.click = true;
}

struct Arguments {
    bool autoplay = false, windowed = false, stats = false;
    int width = 1280, height = 720;
    std::string light;  // work out the light of the rooms and leave it in this folder
    int rays = 512;
    std::string room;  // which one to work out, or nothing for all of them
    std::string edges;  // walk into every corner of every place, and leave maps of them in this folder
    AutoplayOptions auto_;
};

Arguments parse(int argc, char** argv) {
    Arguments a;
    for (int k = 1; k < argc; ++k) {
        const std::string s = argv[k];
        const auto next = [&] { return k + 1 < argc ? std::string(argv[++k]) : std::string(); };
        if (s == "--autoplay") a.autoplay = true;
        else if (s == "--hold-back") a.auto_.holdBack = true;
        else if (s == "--scene") a.auto_.scene = std::atoi(next().c_str());
        else if (s == "--answer") a.auto_.answer = next();
        else if (s == "--shots") a.auto_.shots = next();
        else if (s == "--only") a.auto_.only = next();
        else if (s == "--sound") a.auto_.sound = next();
        else if (s == "--hold-back-at") a.auto_.holdBackAt = std::atoi(next().c_str());
        else if (s == "--onward") a.auto_.onward = true;
        else if (s == "--impatient") a.auto_.impatient = true;
        else if (s == "--twice") a.auto_.twice = true;
        else if (s == "--interrupt") a.auto_.interrupt = static_cast<float>(std::atof(next().c_str()));
        else if (s == "--monkey") a.auto_.monkey = static_cast<unsigned>(std::atoi(next().c_str()));
        else if (s == "--monkey-for") a.auto_.monkeyFor = static_cast<float>(std::atof(next().c_str()));
        else if (s == "--then") a.auto_.then = std::atoi(next().c_str());
        else if (s == "--windowed") a.windowed = true;
        else if (s == "--light") a.light = next();
        else if (s == "--rays") a.rays = std::atoi(next().c_str());
        else if (s == "--room") a.room = next();
        else if (s == "--edges") a.edges = next();
        else if (s == "--stats") a.stats = true;
        else if (s == "--from") {  // a picture from anywhere: x,y,z of the eye and x,y,z of what it looks at
            glm::vec3 eye(0), at(0);
            if (std::sscanf(next().c_str(), "%f,%f,%f,%f,%f,%f", &eye.x, &eye.y, &eye.z, &at.x, &at.y, &at.z) == 6) a.auto_.from.push_back({eye, at});
        } else if (s == "--at") a.auto_.at = next();
        else if (s == "--after") a.auto_.after = static_cast<float>(std::atof(next().c_str()));
        else if (s == "--size") {
            if (std::sscanf(next().c_str(), "%dx%d", &a.width, &a.height) != 2) a.width = 1280, a.height = 720;
        }
    }
    return a;
}

void fullscreen(GLFWwindow* w, bool on) {
    static int x = 80, y = 80, wide = 1280, high = 720;
    const bool is = glfwGetWindowMonitor(w) != nullptr;
    if (is == on) return;
    if (on) {
        glfwGetWindowPos(w, &x, &y);
        glfwGetWindowSize(w, &wide, &high);
        GLFWmonitor* m = glfwGetPrimaryMonitor();
        if (!m) return;
        const GLFWvidmode* mode = glfwGetVideoMode(m);
        glfwSetWindowMonitor(w, m, 0, 0, mode->width, mode->height, mode->refreshRate);
    } else {
        glfwSetWindowMonitor(w, nullptr, x, y, wide, high, 0);
    }
    glfwSwapInterval(1);
}

int run(const Arguments& args) {
    Settings settings;
    const std::filesystem::path folder = keptIn(), path = folder / "settings.ini", place = folder / "progress.txt";
    if (!args.autoplay) settings.load(path);
    if (args.windowed) settings.fullscreen = false;

    glfwSetErrorCallback([](int, const char* text) { std::fprintf(stderr, "window: %s\n", text); });
    if (!glfwInit()) throw std::runtime_error("The window system did not start.");
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_VISIBLE, args.autoplay ? GLFW_FALSE : GLFW_TRUE);
    glfwWindowHint(GLFW_DEPTH_BITS, 0);
    GLFWwindow* window = glfwCreateWindow(args.width, args.height, kTitle, nullptr, nullptr);
    if (!window) throw std::runtime_error("This game needs a graphics card with OpenGL 3.3. Updating the graphics driver usually fixes this.");
    glfwMakeContextCurrent(window);
    if (!gladLoadGL(glfwGetProcAddress)) throw std::runtime_error("OpenGL did not load.");
    if (!args.autoplay && !args.windowed) fullscreen(window, settings.fullscreen);
    glfwSwapInterval(args.autoplay ? 0 : 1);

    int width = args.width, height = args.height;
    if (!args.autoplay) glfwGetFramebufferSize(window, &width, &height);
    Ui ui;
    ui.init();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    ui.begin(width, height, 0);
    ui.centered(Face::Type, 24, ui.width() / 2, 540, "Pouring the water in...", {0.62f, 0.61f, 0.57f, 1});
    glfwSwapBuffers(window);
    glfwPollEvents();

    // The places and the sounds are made from scratch at every start, side by side.
    World world;
    OfficePlace room;
    DinerPlace counter;
    GatehousePlace yard;
    StreetPlace street;
    SchoolPlace ruin(false), lesson(true);
    MeetingPlace hollow(false), meeting(true);
    HalePlace home;
    KitchenPlace kitchen;
    Audio audio;
    const bool pictures = !args.autoplay || !args.auto_.shots.empty();
    {
        // Whatever goes wrong in one of them comes back here, where there is somebody to say so.
        const auto beside = [](auto&& work) { return std::async(std::launch::async, std::forward<decltype(work)>(work)); };
        auto sounds = beside([&] { audio.start(!args.autoplay); });
        auto midnight = beside([&] { counter.build(); });
        auto uphill = beside([&] { street.build(); });
        auto top = beside([&] { ruin.build(), lesson.build(), home.build(); });
        auto hill = beside([&] { hollow.build(), meeting.build(), kitchen.build(); });
        world.build();
        room.build();
        yard.build();
        midnight.get();
        uphill.get();
        top.get();
        hill.get();
        sounds.get();
    }
    Renderer renderer;
    if (pictures) {
        renderer.init(args.autoplay && args.width < 1200 ? 512 : 1024);  // small pictures are for testing, and need no more
        renderer.load(world, ui);
        renderer.load(room, ui);
        renderer.load(counter, ui);
        renderer.load(yard, ui);
        renderer.load(street, ui);
        renderer.load(ruin, ui);
        renderer.load(lesson, ui);
        renderer.load(hollow, ui);
        renderer.load(meeting, ui);
        renderer.load(home, ui);
        renderer.load(kitchen, ui);
    }
    Office office(room);
    Diner diner(counter);
    Gatehouse gatehouse(yard);
    WellHouse wellhouse(world);
    PostOffice postoffice(street);
    School school(ruin, lesson);
    Meetinghouse meetinghouse(hollow, meeting);
    Hale hale(home, hollow);
    Telling telling(world, street, ruin);
    Endings endings(room, counter, yard, kitchen);
    Game game({office, diner, gatehouse, wellhouse, postoffice, school, meetinghouse, hale, telling, endings}, audio, pictures ? &renderer : nullptr, settings);
    audio.volume(settings.volume);
    audio.voices(settings.voices);
    audio.weather(settings.weather);

    if (args.autoplay) {
        Target frame;
        if (pictures) {
            renderer.resize(width, height, 1);
            frame.make(width, height, {GL_RGBA8}, false);
            std::filesystem::create_directories(args.auto_.shots);
        }
        const int result = autoplay(game, audio, args.auto_, [&](const std::string& file) {
            game.draw(renderer, ui, width, height, frame.fbo);  // twice: some panels learn their size from the frame before
            game.draw(renderer, ui, width, height, frame.fbo);
            std::string pixels(static_cast<size_t>(width) * height * 4, '\0');
            glBindFramebuffer(GL_FRAMEBUFFER, frame.fbo);
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            stbi_flip_vertically_on_write(1);
            stbi_write_jpg(file.c_str(), width, height, 4, pixels.data(), 92);
            if (args.stats) std::printf("%s: %d triangles\n", file.c_str(), renderer.trianglesDrawn());
        });
        glfwTerminate();
        return result;
    }

    game.resume(Progress::load(place));

    glfwSetKeyCallback(window, onKey);
    glfwSetMouseButtonCallback(window, onButton);
    if (glfwRawMouseMotionSupported()) glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    double lastX = 0, lastY = 0, last = glfwGetTime(), slow = last;
    int frames = 0, detail = settings.detail;
    bool free = true, first = true;
    width = height = 0;
    while (!glfwWindowShouldClose(window) && !game.quit()) {
        glfwPollEvents();
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        const double now = glfwGetTime();
        const float dt = static_cast<float>(std::min(now - last, 0.05));
        last = now;
        if (w == 0 || h == 0) {  // minimized
            glfwWaitEventsTimeout(0.1);
            continue;
        }
        if (w != width || h != height || settings.detail != detail) {
            width = w;
            height = h;
            detail = settings.detail;
            renderer.resize(w, h, settings.renderScale());
        }
        if (game.wantsCursor() != free) {
            free = game.wantsCursor();
            glfwSetInputMode(window, GLFW_CURSOR, free ? GLFW_CURSOR_NORMAL : GLFW_CURSOR_DISABLED);
            first = true;
        }
        Input in;
        double x, y;
        glfwGetCursorPos(window, &x, &y);
        if (first) lastX = x, lastY = y, first = false;
        if (!free) in.look = glm::vec2(x - lastX, lastY - y) * 0.0021f * settings.look;
        int ww, wh;
        glfwGetWindowSize(window, &ww, &wh);
        in.cursor = glm::vec2(x, y) * (1080.0f / static_cast<float>(std::max(wh, 1)));
        in.cursorMoved = free && (x != lastX || y != lastY);
        lastX = x;
        lastY = y;
        const auto held = [&](int a, int b) { return glfwGetKey(window, a) == GLFW_PRESS || glfwGetKey(window, b) == GLFW_PRESS ? 1.0f : 0.0f; };
        in.move = {held(GLFW_KEY_D, GLFW_KEY_RIGHT) - held(GLFW_KEY_A, GLFW_KEY_LEFT), held(GLFW_KEY_W, GLFW_KEY_UP) - held(GLFW_KEY_S, GLFW_KEY_DOWN)};
        in.run = held(GLFW_KEY_LEFT_SHIFT, GLFW_KEY_RIGHT_SHIFT) > 0;
        in.use = pressed.use, in.torch = pressed.torch, in.book = pressed.book, in.back = pressed.back;
        in.older = pressed.older, in.letters = pressed.letters;
        in.up = pressed.up, in.down = pressed.down, in.left = pressed.left, in.right = pressed.right;
        in.click = pressed.click, in.number = pressed.number;
        if (pressed.screen) {
            settings.fullscreen = !settings.fullscreen;
            fullscreen(window, settings.fullscreen);
            settings.save(path);
        }
        pressed = {};
        if (!glfwGetWindowAttrib(window, GLFW_FOCUSED) && !free) in.back = true;  // looked away: pause

        game.update(dt, in);
        if (game.settingsChanged()) {
            settings.save(path);
            audio.volume(settings.volume);
            audio.voices(settings.voices);
            audio.weather(settings.weather);
            fullscreen(window, settings.fullscreen);
        }
        if (game.progressChanged()) game.progress().save(place);
        game.draw(renderer, ui, width, height, 0);
        renderer.keepUp(dt);
        glfwSwapBuffers(window);
        ++frames;
        if (now - slow >= 1) {  // by the clock: sixty frames are a third of a second on some screens
            const double each = (now - slow) * 1000 / frames;
            if (args.stats) {
                std::printf("%.1f ms a frame, %.1f of them the graphics card's, at %.0f%%, %d triangles\n", each, renderer.cost(), 100 * renderer.pace(), renderer.trianglesDrawn());
                std::fflush(stdout);
            }
            slow = now, frames = 0;
        }
    }
    glfwTerminate();
    return 0;
}
}  // namespace

// For whoever changes a room: its lamps, worked out in full.
static int light(const std::string& folder, int rays, const std::string& room) {
    Lightfield::again = rays;
    std::filesystem::create_directories(folder);
    const auto keep = [&](Place& place) {
        if (!place.light.any()) return;
        const std::string all = place.light.pack();
        std::ofstream(folder + "/" + place.light.name + ".light", std::ios::binary).write(all.data(), static_cast<std::streamsize>(all.size()));
        std::printf("%s: %zu points, %zu bytes\n", place.light.name.c_str(), place.light.laid.size() / 8, all.size());
    };
    const auto wanted = [&](const char* name) { return room.empty() || room == name; };
    if (wanted("office")) { OfficePlace p; p.build(); keep(p); }
    if (wanted("gatehouse")) { GatehousePlace p; p.build(); keep(p); }
    if (wanted("school")) { SchoolPlace p(true); p.build(); keep(p); }
    if (wanted("meetinghouse")) { MeetingPlace p(true); p.build(); keep(p); }
    if (wanted("hale")) { HalePlace p; p.build(); keep(p); }
    if (wanted("kitchen")) { KitchenPlace p; p.build(); keep(p); }
    if (wanted("diner")) { DinerPlace p; p.build(); keep(p); }
    return 0;
}

int main(int argc, char** argv) {
    try {
        const Arguments args = parse(argc, argv);
        if (!args.edges.empty()) return edges(args.edges, args.room) > 0;
        return args.light.empty() ? run(args) : light(args.light, args.rays, args.room);
    } catch (const std::exception& e) {
        complain(e.what());
        return 1;
    }
}
