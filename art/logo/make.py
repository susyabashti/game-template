#!/usr/bin/env python3
"""Makes the picture of the app's icon from icon.svg. macOS cuts its rounded shape and adds the background, which is in
platforms/macos/AppIcon.icon/icon.json. Run it after every change:  python3 art/logo/make.py"""
import pathlib

import resvg_py

here = pathlib.Path(__file__).parent
out = here.parents[1] / "platforms/macos/AppIcon.icon/Assets/icon.png"
out.write_bytes(bytes(resvg_py.svg_to_bytes(svg_string=(here / "icon.svg").read_text(), width=1024, height=1024)))
print("Wrote", out)
