import os
import urllib.request
from PIL import Image, ImageDraw, ImageFont

# 1. Download Roboto font
font_url = "https://github.com/googlefonts/roboto/raw/main/src/hinted/Roboto-Regular.ttf"
font_path = "Roboto-Regular.ttf"

if not os.path.exists(font_path):
    print("Downloading Roboto font...")
    urllib.request.urlretrieve(font_url, font_path)
    print("Downloaded.")

# 2. Setup PIL
width = 32
height = 64
# Size 48 is safe for 64 height (leaves room for ascenders/descenders)
font = ImageFont.truetype(font_path, 48)

out_file = open("kernel/src/font_smooth.h", "w")
out_file.write("#pragma once\n\n")
out_file.write("#include <stdint.h>\n\n")
out_file.write("// 32x64 Anti-Aliased Alpha Font (ASCII 32-126)\n")
out_file.write("extern const uint8_t font32x64_alpha[95][2048];\n")
out_file.close()

out_file = open("kernel/src/font_smooth.c", "w")
out_file.write("#include \"font_smooth.h\"\n\n")
out_file.write("const uint8_t font32x64_alpha[95][2048] = {\n")

for i in range(32, 127):
    char = chr(i)
    img = Image.new('L', (width, height), 0) # Black background
    draw = ImageDraw.Draw(img)
    
    # We DO NOT center the text dynamically. If we do, letters jump up and down!
    # Instead, we draw at a fixed position so the baseline is consistent for all letters.
    # We anchor the text at top-left (x=2, y=4).
    draw.text((2, 4), char, font=font, fill=255)
    
    pixels = list(img.getdata())
    
    out_file.write("    { // ASCII %d '%s'\n        " % (i, char if char != '\\' else '\\\\'))
    for j, val in enumerate(pixels):
        out_file.write(f"0x{val:02x}, ")
        if (j + 1) % 16 == 0:
            out_file.write("\n        ")
    out_file.write("\n    },\n")

out_file.write("};\n")
out_file.close()
print("Generated kernel/src/font_smooth.h and .c successfully!")
