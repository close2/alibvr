#!/bin/bash

# Compiles the code of the documentation, updates it in README*.md and
# cpp/*.md, and creates the doxygen documentation in gh-pages/doxygen.

set -e
cd "$(dirname "$0")"

make -C doc/code
tools/build_docs.py --doxygen
