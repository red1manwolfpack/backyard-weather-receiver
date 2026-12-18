# PlatformIO pre-build step: gzip web/index.html into src/page.h
import gzip, os
try:
    Import("env")
    root = env.subst("$PROJECT_DIR")
except NameError:
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
html = open(os.path.join(root, "web", "index.html"), "rb").read()
gz = gzip.compress(html, 9, mtime=0)
out = ["// Generated from web/index.html by tools/make_page.py. Do not edit.", "#pragma once", "#include <pgmspace.h>",
       "const unsigned int PAGE_GZ_LEN = %d;" % len(gz), "const unsigned char PAGE_GZ[] PROGMEM = {"]
for i in range(0, len(gz), 20):
    out.append("  " + ",".join(str(b) for b in gz[i:i+20]) + ",")
out.append("};")
path = os.path.join(root, "src", "page.h")
text = "\n".join(out) + "\n"
if not os.path.exists(path) or open(path).read() != text:
    open(path, "w").write(text)
print("page.h: %d bytes gzipped" % len(gz))
