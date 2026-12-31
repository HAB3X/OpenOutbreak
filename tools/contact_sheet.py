"""Puts many pictures on one sheet, half as wide and high, each with its name below it."""
import pictures

ACROSS, DOWN, LABEL, GAP = 256, 224, 12, 4
BACKGROUND, INK = 40, 255
# 3 by 5 dots a letter, a row in each octal digit; what the names here need
LETTERS = {"0": 0o75557, "1": 0o26227, "2": 0o71747, "3": 0o71717, "4": 0o55711, "5": 0o74717, "6": 0o74757, "7": 0o71122, "8": 0o75757,
           "9": 0o75717, "-": 0o00700, "r": 0o00644, "a": 0o75755, "b": 0o65656, "c": 0o74447, "d": 0o65556, "e": 0o74747, "f": 0o74744,
           "g": 0o74557, "h": 0o55755, "i": 0o72227, "j": 0o11157, "k": 0o55655, "l": 0o44447, "m": 0o57755, "n": 0o65555, "o": 0o75557,
           "p": 0o75744, "q": 0o75571, "s": 0o74717, "t": 0o72222, "u": 0o55557, "v": 0o55552, "w": 0o55775, "x": 0o55255, "y": 0o55222,
           "z": 0o71247, "_": 0o00007, " ": 0}


def write_label(sheet, width, x, y, text):
    for n, letter in enumerate(text.lower()):
        shape = LETTERS.get(letter, 0o77777)
        for dot in range(15):
            if shape >> (14 - dot) & 1:
                for row in range(2):                       # twice as large
                    at = 3 * ((y + 2 * (dot // 3) + row) * width + x + 8 * n + 2 * (dot % 3))
                    sheet[at:at + 6] = bytes([INK]) * 6


def write(path, files, columns):
    """`files`: {name: PPM or PNG file}. A picture that is not 512 by 448 is an error of the caller's."""
    rows = -(-len(files) // columns)
    width, height = columns * (ACROSS + GAP) + GAP, rows * (DOWN + LABEL + GAP) + GAP
    sheet = bytearray([BACKGROUND]) * (3 * width * height)
    for n, (name, file) in enumerate(files.items()):
        wide, high, dots = (pictures.read_png if file.suffix == ".png" else pictures.read_ppm)(file)
        if (wide, high) != (2 * ACROSS, 2 * DOWN):
            raise ValueError(f"{file} is {wide} by {high}")
        x, y = GAP + n % columns * (ACROSS + GAP), GAP + n // columns * (DOWN + LABEL + GAP)
        for row in range(DOWN):
            line = dots[6 * row * wide:6 * row * wide + 3 * wide]
            at = 3 * ((y + row) * width + x)
            for colour in range(3):
                sheet[at + colour:at + 3 * ACROSS:3] = line[colour::6]
        write_label(sheet, width, x + 2, y + DOWN + 1, name)
    pictures.write_png(path, width, height, bytes(sheet))
