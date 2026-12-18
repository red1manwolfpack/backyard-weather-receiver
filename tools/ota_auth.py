# PlatformIO pre-build step for wireless uploads: reads OTA_PASSWORD from src/secrets.h
import os, re
Import("env")
path = os.path.join(env.subst("$PROJECT_DIR"), "src", "secrets.h")
txt = open(path).read() if os.path.exists(path) else ""
m = re.search(r'#define\s+OTA_PASSWORD\s+"([^"]+)"', txt)
if m:
    env.Append(UPLOAD_FLAGS=["--auth=" + m.group(1)])
