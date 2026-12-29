import os, glob, subprocess, struct
from PIL import Image

files = glob.glob("cd/SPRITES/*.png") + glob.glob("cd/SPRITES/*.PNG")
if files:
    img = Image.open(files[0]).convert("RGB")
    w, h = img.size
    play_area = img.crop((115, 100, w - 10, 1360))
    pw, ph = play_area.size
    bg_color = play_area.getpixel((5, 5))

    visited = [[False]*pw for _ in range(ph)]
    sprites = []
    for y in range(ph):
        for x in range(pw):
            if not visited[y][x] and play_area.getpixel((x, y)) != bg_color:
                stack = [(x, y)]
                min_x, max_x, min_y, max_y = x, x, y, y
                visited[y][x] = True
                while stack:
                    cx, cy = stack.pop()
                    min_x, max_x = min(min_x, cx), max(max_x, cx)
                    min_y, max_y = min(min_y, cy), max(max_y, cy)
                    for dx, dy in [(-1,0),(1,0),(0,-1),(0,1),(-1,-1),(1,1),(-1,1),(1,-1)]:
                        nx, ny = cx + dx, cy + dy
                        if 0 <= nx < pw and 0 <= ny < ph and not visited[ny][nx]:
                            if play_area.getpixel((nx, ny)) != bg_color:
                                visited[ny][nx] = True
                                stack.append((nx, ny))
                sw, sh = max_x - min_x + 1, max_y - min_y + 1
                if 16 <= sw <= 64 and 20 <= sh <= 64:
                    sprites.append((min_y // 40, min_x, min_y, max_x + 1, max_y + 1))

    sprites.sort(key=lambda s: (s[0], s[1]))
    count = min(len(sprites), 32)
    for idx in range(count):
        _, x1, y1, x2, y2 = sprites[idx]
        crop = play_area.crop((x1, y1, x2, y2))
        canvas = Image.new("RGB", (48, 48), (0, 255, 0))
        pixels = crop.load()
        for py in range(crop.height):
            for px in range(crop.width):
                if pixels[px, py] == bg_color:
                    pixels[px, py] = (0, 255, 0)
        canvas.paste(crop, ((48 - crop.width) // 2, 48 - crop.height))
        # Konvertera direkt till Sega Saturn 15-bit RGB555 (.BIN) med 0x0000 som transparens
        cpix = canvas.load()
        bin_data = bytearray()
        for py in range(48):
            for px in range(48):
                r, g, b = cpix[px, py]
                if r < 16 and g > 240 and b < 16:
                    val = 0x0000 # Transparent pixel på Saturn
                else:
                    val = 0x8000 | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3)
                bin_data.extend(struct.pack(">H", val))
        with open(f"jo_engine/Projects/SonicEngine/cd/SPRITES/SONIC{idx}.BIN", "wb") as bf:
            bf.write(bin_data)
