import os, glob, struct
from PIL import Image

files = glob.glob("cd/SPRITES/*.png") + glob.glob("cd/SPRITES/*.PNG")
with open("jo_engine/Projects/SonicEngine/sonic_sprites.h", "w") as sh_out:
    sh_out.write("#ifndef SONIC_SPRITES_H\n#define SONIC_SPRITES_H\n#include <jo/jo.h>\n\n")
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
                        sprites.append((min_y // 50, min_x, min_y, max_x + 1, max_y + 1))

        sprites.sort(key=lambda s: (s[0], s[1]))
        count = min(len(sprites), 96)
        sh_out.write(f"#define TOTAL_SONIC_FRAMES {count}\n")
        sh_out.write(f"static const jo_color sonic_frames[{count}][2304] = {{\n")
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
            cpix = canvas.load()
            vals = []
            for py in range(48):
                for px in range(48):
                    r, g, b = cpix[px, py]
                    if r < 16 and g > 240 and b < 16:
                        vals.append("0x0000")
                    else:
                        val = 0x8000 | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3)
                        vals.append(f"0x{val:04X}")
            sh_out.write("    { " + ", ".join(vals) + " },\n")
        sh_out.write("};\n")
    else:
        sh_out.write("#define TOTAL_SONIC_FRAMES 1\nstatic const jo_color sonic_frames[1][2304] = {{0}};\n")
    sh_out.write("#endif\n")

def decompress_kosinski(data):
    out = bytearray()
    pos = 0
    def read_desc():
        nonlocal pos
        val = data[pos] | (data[pos+1] << 8)
        pos += 2
        return val
    desc = read_desc()
    bits_left = 16
    def get_bit():
        nonlocal desc, bits_left
        bit = desc & 1
        desc >>= 1
        bits_left -= 1
        if bits_left == 0:
            desc = read_desc()
            bits_left = 16
        return bit
    while pos < len(data):
        if get_bit() == 1:
            out.append(data[pos])
            pos += 1
        else:
            if get_bit() == 0:
                length = ((get_bit() << 1) | get_bit()) + 2
                offset = data[pos] - 256
                pos += 1
            else:
                low, high = data[pos], data[pos+1]
                pos += 2
                offset = (((high & 0xF8) << 5) | low) - 8192
                length = high & 0x07
                if length == 0:
                    length = data[pos]
                    pos += 1
                    if length == 0: break
                    if length == 1: continue
                    length += 1
                else:
                    length += 2
            for _ in range(length):
                out.append(out[len(out) + offset])
    return bytes(out)

def decompress_enigma(data):
    out = bytearray()
    packet_bits, render_flags = data[0], data[1]
    inc_word = (data[2] << 8) | data[3]
    common_word = (data[4] << 8) | data[5]
    pos, bit_buf, bits_in_buf = 6, 0, 0
    def get_bits(n):
        nonlocal pos, bit_buf, bits_in_buf
        while bits_in_buf < n:
            b = data[pos] if pos < len(data) else 0
            pos += 1
            bit_buf = (bit_buf << 8) | b
            bits_in_buf += 8
        bits_in_buf -= n
        val = (bit_buf >> bits_in_buf) & ((1 << n) - 1)
        bit_buf &= (1 << bits_in_buf) - 1
        return val
    def read_inline():
        flags = 0
        for mask in [0x10, 0x08, 0x04, 0x02, 0x01]:
            if (render_flags & mask) and get_bits(1):
                flags |= (mask << 11)
        return flags | get_bits(packet_bits)
    while True:
        if get_bits(1) == 0:
            mode = get_bits(1)
            count = get_bits(4) + 1
            for _ in range(count):
                out.extend(struct.pack(">H", inc_word if mode == 0 else common_word))
                if mode == 0: inc_word = (inc_word + 1) & 0xFFFF
        else:
            mode = get_bits(2)
            count = get_bits(4) + 1
            if mode == 3 and count == 16: break
            if mode == 0:
                val = read_inline()
                for _ in range(count): out.extend(struct.pack(">H", val))
            elif mode == 1:
                val = read_inline()
                for _ in range(count):
                    out.extend(struct.pack(">H", val))
                    val = (val + 1) & 0xFFFF
            elif mode == 2:
                val = read_inline()
                for _ in range(count):
                    out.extend(struct.pack(">H", val))
                    val = (val - 1) & 0xFFFF
            elif mode == 3:
                for _ in range(count): out.extend(struct.pack(">H", read_inline()))
    return bytes(out)

zone_files = []
for folder in ["Zones", "zones"]:
    if os.path.isdir(folder):
        for ext in ["*.bin", "*.BIN", "*.kos", "*.KOS", "*.eni", "*.ENI"]:
            zone_files.extend(glob.glob(os.path.join(folder, ext)))

with open("jo_engine/Projects/SonicEngine/zones_data.h", "w") as out_h:
    out_h.write("#ifndef ZONES_DATA_H\n#define ZONES_DATA_H\n\n")
    for zfile in sorted(set(zone_files)):
        fname = os.path.basename(zfile)
        base, ext = os.path.splitext(fname)
        ext_low = ext.lower()
        c_name = "zone_" + "".join(c if c.isalnum() else "_" for c in base).lower()
        if ext_low == ".kos": c_name += "_chunks"
        elif ext_low == ".eni": c_name += "_blocks"
        with open(zfile, "rb") as f:
            raw = f.read()
        if ext_low == ".kos" or "256" in base:
            try: raw = decompress_kosinski(raw)
            except Exception as e: print(f"Varning Kosinski {zfile}: {e}")
        elif ext_low == ".eni" or "16" in base:
            try: raw = decompress_enigma(raw)
            except Exception as e: print(f"Varning Enigma {zfile}: {e}")
        hex_vals = ", ".join(f"0x{b:02X}" for b in raw)
        out_h.write(f"static const unsigned char {c_name}[{len(raw)}] = {{\n    {hex_vals}\n}};\n\n")
        print(f"Exporterade {zfile} -> {c_name} ({len(raw)} bytes)")
    out_h.write("#endif\n")
