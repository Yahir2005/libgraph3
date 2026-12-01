#ifndef LIBGRAPH3_IOMANIP_H
#define LIBGRAPH3_IOMANIP_H

/* Cabecera puente para códigos Turbo C++ que usan #include <iomanip.h> */
#ifdef __cplusplus
#include <iomanip>
#include <iostream>
using std::setw;
using std::setprecision;
using std::setfill;
using std::setbase;
using std::setiosflags;
using std::resetiosflags;
using std::dec;
using std::hex;
using std::oct;
using std::fixed;
using std::scientific;
using std::showpos;
using std::noshowpos;
using std::boolalpha;
using std::noboolalpha;
#else
#include <stdio.h>
#endif

#endif /* LIBGRAPH3_IOMANIP_H */
