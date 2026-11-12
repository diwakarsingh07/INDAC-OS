import sys
from PIL import Image

def convert_icon(image_path, output_path, size=48, var_name="icon"):
    try:
        img = Image.open(image_path).convert('RGBA')
    except Exception as e:
        print(f"Error opening image: {e}")
        sys.exit(1)

    img = img.resize((size, size), Image.Resampling.LANCZOS)
    width, height = img.size
    pixels = list(img.getdata())

    with open(output_path, 'w') as f:
        f.write("#pragma once\n")
        f.write("#include <stdint.h>\n\n")
        f.write(f"#define {var_name.upper()}_WIDTH {width}\n")
        f.write(f"#define {var_name.upper()}_HEIGHT {height}\n\n")
        f.write(f"const uint32_t {var_name}_pixels[{width * height}] = {{\n    ")
        
        for i, pixel in enumerate(pixels):
            r, g, b, a = pixel
            hex_val = f"0x{a:02X}{r:02X}{g:02X}{b:02X}"
            f.write(f"{hex_val}, ")
            if (i + 1) % 8 == 0:
                f.write("\n    ")

        f.write("\n};\n")
    print(f"Converted {image_path} to {output_path} ({width}x{height})")

if __name__ == "__main__":
    convert_icon(sys.argv[1], sys.argv[2], 48, sys.argv[3])
