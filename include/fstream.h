#ifndef LIBGRAPH3_FSTREAM_H
#define LIBGRAPH3_FSTREAM_H

/* Cabecera puente de compatibilidad para códigos Turbo C++ (#include <fstream.h>) */
#ifdef __cplusplus
#include <fstream>
#include "iostream.h"
using std::ifstream;
using std::ofstream;
using std::fstream;
using std::filebuf;
#else
#include <stdio.h>
#endif

#endif /* LIBGRAPH3_FSTREAM_H */
