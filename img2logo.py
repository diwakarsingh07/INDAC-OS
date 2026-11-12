#!/usr/bin/env python3
import sys
from PIL import Image

def convert_image(image_path, output_path, max_size=300):
    try:
        # Open the image
        img = Image.open(image_path).convert('RGBA')
    except Exception as e:
        print(f"Error opening image: {e}")
        sys.exit(1)

    # Resize image while preserving aspect ratio so it fits nicely on screen
    img.thumbnail((max_size, max_size), Image.Resampling.LANCZOS)
    width, height = img.size

    pixels = list(img.getdata())

    with open(output_path, 'w') as f:
        f.write("#pragma once\n")
        f.write("#include <stdint.h>\n\n")
        f.write(f"#define LOGO_WIDTH {width}\n")
        f.write(f"#define LOGO_HEIGHT {height}\n\n")
        
        f.write(f"const uint32_t logo_pixels[{width * height}] = {{\n    ")
        
        for i, pixel in enumerate(pixels):
            r, g, b, a = pixel
            
            # If the pixel is mostly transparent, we can just treat it as black 
            # (or any background color you prefer). Limine framebuffer doesn't use alpha blending 
            # natively unless we write it, so we'll just encode standard RGB.
            # Format: 0x00RRGGBB
            hex_val = f"0x00{r:02X}{g:02X}{b:02X}"
            
            f.write(f"{hex_val}, ")
            
            # Newline every 8 pixels for readability
            if (i + 1) % 8 == 0:
                f.write("\n    ")

        f.write("\n};\n")
    print(f"Successfully converted {image_path} to {output_path} ({width}x{height})!")

if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("Usage: python3 img2logo.py <path_to_image> [output_file.h]")
        sys.exit(1)
        
    input_img = sys.argv[1]
    output_hdr = sys.argv[2] if len(sys.argv) > 2 else "kernel/src/logo.h"
    
    convert_image(input_img, output_hdr)
