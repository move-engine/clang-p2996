// RUN: split-file %s %t
// RUN: sed 's|DIR|%/t|g' %t/vfs.in > %t/vfs.yaml
// RUN: clang-scan-deps --mode=preprocess-dependency-directives -format=p1689 \
// RUN:   -- %clang++ -std=c++20 -c %t/use.cpp -o %t/use.o -ivfsoverlay %t/vfs.yaml \
// RUN:   | FileCheck %s --check-prefix=OVERLAY --implicit-check-not=Original
// RUN: clang-scan-deps --mode=preprocess-dependency-directives -format=p1689 \
// RUN:   -- %clang++ -std=c++20 -c %t/use.cpp -o %t/use.o \
// RUN:   | FileCheck %s --check-prefix=DISK --implicit-check-not=Replacement

// The virtual path also exists on disk. Its directive offsets are outside
// the replacement buffer, and its dependency is not part of the overlaid TU.
// OVERLAY: "logical-name": "Replacement"
// DISK: "logical-name": "Original"

//--- vfs.in
{"version": 0, "roots": [{"type": "file", "name": "DIR/select.h",
  "external-contents": "DIR/other.h", "use-external-name": false}]}

//--- use.cpp
#include "select.h"
#ifdef SELECTED
import Replacement;
#else
import Original;
#endif

//--- select.h
// Force the first directive past the end of the replacement buffer.
#define ORIGINAL

//--- other.h
#define SELECTED
