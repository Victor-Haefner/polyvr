#include "VRGlutExtensions.h"
#include "core/utils/system/VRSystem.h"
#include "core/objects/material/VRTexture.h"

#include <GL/glx.h>

Display* xdisplay = 0;
XID xwindow = 0;
XID xwindowDiag = 0;
string backend;

void initGlutExtensions() {
    string XDG_SESSION_TYPE = getSystemVariable("XDG_SESSION_TYPE");
    string DISPLAY = getSystemVariable("DISPLAY");
    string WAYLAND_DISPLAY = getSystemVariable("WAYLAND_DISPLAY");

    if (WAYLAND_DISPLAY != "" || XDG_SESSION_TYPE == "wayland") backend = "wayland";
    else if (DISPLAY != "" || XDG_SESSION_TYPE == "x11") backend = "x11";

    // TODO: use backend variable to guard x11 calls

    xdisplay = glXGetCurrentDisplay();
    xwindow = glXGetCurrentDrawable();
}

void initGlutDialogExtensions(string name) {
    xwindowDiag = glXGetCurrentDrawable();
}

void setWindowIcon(string s, bool dialog) {
    // TODO
}

void maximizeWindow() {
    XEvent xev;
    xev.xclient.type = ClientMessage;
    xev.xclient.serial = 0;
    xev.xclient.send_event = True;
    xev.xclient.display = xdisplay;
    xev.xclient.window = xwindow;
    xev.xclient.message_type = XInternAtom(xdisplay, "_NET_WM_STATE", False);
    xev.xclient.format = 32;
    xev.xclient.data.l[0] = 1; // _NET_WM_STATE_ADD
    xev.xclient.data.l[1] = XInternAtom(xdisplay, "_NET_WM_STATE_MAXIMIZED_HORZ", False);
    xev.xclient.data.l[2] = XInternAtom(xdisplay, "_NET_WM_STATE_MAXIMIZED_VERT", False);
    xev.xclient.data.l[3] = 0; // no second property
    xev.xclient.data.l[4] = 0;

    Window root = DefaultRootWindow(xdisplay);
    XSendEvent(xdisplay, root, False, SubstructureRedirectMask | SubstructureNotifyMask, &xev);
}


void set_x11_icon_list(IconList& iconList) {

    Atom net_wm_icon = XInternAtom(xdisplay, "_NET_WM_ICON", False);
    Atom cardinal = XInternAtom(xdisplay, "CARDINAL", False);

    XChangeProperty (xdisplay, xwindow, net_wm_icon, cardinal, 32, PropModeReplace, (uint8_t*) iconList.data, iconList.size);
}






Icon::Icon(int w, int h) : w(w), h(h) {
    data = (uint64_t*)malloc ((w*h) * sizeof(uint64_t));
}
Icon::~Icon() { if (data) free(data); }

IconList::IconList() {}
IconList::~IconList() { if (data) free(data); }

uint64_t* IconList::add(int w, int h) {
    images.push_back( shared_ptr<Icon>(new Icon(w,h)) );
    return images[images.size()-1]->data;
}

void IconList::compile() {
    size = 0;
    for (auto& img : images) size += img->w*img->h + 2;
    if (data) free(data);
    data = (uint64_t*)malloc (size * sizeof(uint64_t));

    int k=0;
    for (auto& img : images) {
        data[k+0] = img->w;
        data[k+1] = img->h;
        for (int i=0; i<img->w*img->h; i++) data[k+i+2] = img->data[i];
        k += img->w*img->h+2;
    }
}


void IconList::load(string path) {
    auto img = OSG::VRTexture::create();
    if (img->read(path)) {
        auto size = img->getSize();
        auto pixels = img->getPixels(true);
        uint64_t* p = add(size[0], size[1]);
        for (auto& pi : pixels) {
            uint8_t r = pi[0] * 255.0;
            uint8_t g = pi[1] * 255.0;
            uint8_t b = pi[2] * 255.0;
            uint8_t a = pi[3] * 255.0;

            *p++ = a << 24 | r << 16 | g << 8 | b ;
        }
    } else cout << "Warning! could not load icon " << path << endl;
}

void IconList::addTest() {
    int width = 32;
    int height = 32;
    uint64_t* p = add(width, height);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            uint8_t r = x*255.0/(width-1);
            uint8_t g = y*255.0/(height-1);
            uint8_t b = 0;
            uint8_t a = 255;

            *p++ = a << 24 | r << 16 | g << 8 | b ;
        }
    }
}

void IconList::apply() {
    compile();
    if (backend == "x11") set_x11_icon_list(*this);
    //else // TODO, implement wayland here
}
