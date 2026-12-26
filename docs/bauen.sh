#!/bin/sh
# Puts the simulator that owl_watch/build.sh has made beside the page. Then the folder is complete and can be published as it is
set -e; cd "$(dirname "$0")"; cp ../owl_watch/page/owl-core.js ../owl_watch/page/owl-books.js .; python3 titelbild.py; ls -l
