#include "web_helper.h"

#include <stdio.h>

/*
 * This executable exists only so the application's main() never has to call
 * cef_execute_process(). CEF spawns it for render/GPU/utility sub-processes via
 * CefSettings.browser_subprocess_path.
 */
int main(int argc, char **argv) {
    int rc = lg_web_helper_main(argc, argv);
    if (rc < 0) {
        fprintf(stderr,
                "libgraph3-webhelper: this executable is a CEF sub-process "
                "helper and must not be run directly.\n");
        return 1;
    }
    return rc;
}
