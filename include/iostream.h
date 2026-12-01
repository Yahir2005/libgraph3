#ifndef LIBGRAPH3_IOSTREAM_H
#define LIBGRAPH3_IOSTREAM_H

/* Cabecera puente de compatibilidad para códigos Turbo C++ (#include <iostream.h>) */
#ifdef __cplusplus
#include <iostream>
#include "iomanip.h"
using std::cin;
using std::cout;
using std::cerr;
using std::clog;
using std::endl;
using std::ends;
using std::flush;
using std::ios;
using std::istream;
using std::ostream;
using std::iostream;
using std::streambuf;
using std::ws;
#else
#include <stdio.h>
#endif

#endif /* LIBGRAPH3_IOSTREAM_H */
