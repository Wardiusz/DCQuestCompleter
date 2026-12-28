// Dummy process started under a game's executable name. No Qt: it is copied to
// temporary folders, so it must not depend on libraries next to the main app.
#ifdef _WIN32
#include <windows.h>

static LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = inst;
    wc.lpszClassName = L"DCQCRunner";
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowW(wc.lpszClassName, L"Dummy game", WS_OVERLAPPEDWINDOW,
                              CW_USEDEFAULT, CW_USEDEFAULT, 320, 120, nullptr, nullptr, inst, nullptr);
    ShowWindow(hwnd, SW_SHOWMINNOACTIVE);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) DispatchMessageW(&msg);
    return 0;
}
#else
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <csignal>
#include <string>
#include <sys/prctl.h>
#include <unistd.h>

int main(int, char* argv[]) {
    std::signal(SIGTERM, [](int) { _exit(0); });
    std::signal(SIGINT, [](int) { _exit(0); });
    prctl(PR_SET_PDEATHSIG, SIGTERM); // do not outlive the app

    Display* display = XOpenDisplay(nullptr); // X11 or XWayland
    if (!display)
        for (;;) pause();

    std::string name = argv[0];
    name = name.substr(name.find_last_of('/') + 1);

    Window window = XCreateSimpleWindow(display, DefaultRootWindow(display), 0, 0, 320, 120, 0, 0,
                                        WhitePixel(display, DefaultScreen(display)));
    XStoreName(display, window, name.c_str());
    XClassHint hint{name.data(), name.data()};
    XSetClassHint(display, window, &hint);
    const long pid = getpid();
    XChangeProperty(display, window, XInternAtom(display, "_NET_WM_PID", False), XA_CARDINAL, 32,
                    PropModeReplace, reinterpret_cast<const unsigned char*>(&pid), 1);
    Atom close = XInternAtom(display, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(display, window, &close, 1);
    XMapWindow(display, window);

    XEvent event;
    for (;;) {
        XNextEvent(display, &event);
        if (event.type == ClientMessage && static_cast<Atom>(event.xclient.data.l[0]) == close)
            break;
    }
    XCloseDisplay(display);
    return 0;
}
#endif
