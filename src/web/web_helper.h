#ifndef LIBGRAPH3_WEB_HELPER_H
#define LIBGRAPH3_WEB_HELPER_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Runs the CEF sub-process entry point for libgraph3-webhelper.
 * Returns the process exit code (>= 0) or -1 if this is the browser process.
 */
int lg_web_helper_main(int argc, char **argv);

#ifdef __cplusplus
}
#endif

#endif /* LIBGRAPH3_WEB_HELPER_H */
