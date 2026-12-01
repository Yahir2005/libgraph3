#ifndef LIBGRAPH3_IOSTREAM_H
#define LIBGRAPH3_IOSTREAM_H

/* Cabecera puente de compatibilidad para códigos Turbo C++ (#include <iostream.h>) */
#ifdef __cplusplus
#include <iostream>
#include <iomanip>
using namespace std;
#else
#include <stdio.h>
#endif

#endif /* LIBGRAPH3_IOSTREAM_H */
