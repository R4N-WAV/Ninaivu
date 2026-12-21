#include <X11/Xlib.h>
#include <unistd.h>
int main(){Display*d=XOpenDisplay(0);if(!d)return 1;XInternAtom(d,"_XEMBED_INFO",False);XSync(d,False);sleep(600);return 0;}
