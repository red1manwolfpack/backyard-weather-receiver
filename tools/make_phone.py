# Makes docs/phone/index.html, the phone page that reads a station from Weather Underground,
# from the same web/index.html the receiver serves. Run after changing web/index.html.
import os
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
src = open(os.path.join(root, "web", "index.html"), encoding="utf-8").read()
assert src.count("<head>") == 1
out = src.replace("<head>", "<head>\n<script>window.REMOTE_PAGE=1</script>", 1)
out = out.replace("<title>Backyard weather console</title>", "<title>Home Weather</title>\n<meta property=\"og:title\" content=\"Home Weather\">", 1)
out = out.replace('<meta name="apple-mobile-web-app-title" content="Weather">', '<meta name="apple-mobile-web-app-title" content="Weather">\n<meta name="referrer" content="no-referrer">\n<link rel="apple-touch-icon" href="icon.png">\n<link rel="icon" type="image/png" href="icon.png">', 1)
os.makedirs(os.path.join(root, "docs", "phone"), exist_ok=True)
open(os.path.join(root, "docs", "phone", "index.html"), "w", encoding="utf-8").write(out)
print("Wrote docs/phone/index.html")
