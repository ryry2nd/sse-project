import ast
import re
import sys
from pathlib import Path

scancode_source = Path(sys.argv[1])
keycode_source = Path(sys.argv[2])
video_source = Path(sys.argv[3])
output = Path(sys.argv[4])


def read_header(source):
    text = source.read_text(encoding="utf-8")
    return re.sub(r"/\*.*?\*/|//[^\n]*", "", text, flags=re.DOTALL)


def parse_scancodes(text):
    entries = re.findall(
        r"\bSDL_SCANCODE_([A-Z0-9_]+)\s*=\s*(\d+)\b",
        text
    )

    if not entries:
        raise RuntimeError("No scancodes found")

    return [(name, int(value)) for name, value in entries]


def parse_integer_expression(expression, values):
    expression = re.sub(
        r"\b(0[xX][0-9A-Fa-f]+|\d+)[uUlL]+\b",
        r"\1",
        expression
    )

    expression = re.sub(
        r"SDL_UINT64_C\s*\(\s*(.*?)\s*\)",
        r"\1",
        expression
    )

    tree = ast.parse(expression.strip(), mode="eval")

    def evaluate(node):
        if isinstance(node, ast.Expression):
            return evaluate(node.body)

        if isinstance(node, ast.Constant) and isinstance(node.value, int):
            return node.value

        if isinstance(node, ast.Name):
            if node.id not in values:
                raise ValueError(f"Unknown constant: {node.id}")
            return values[node.id]

        if isinstance(node, ast.BinOp):
            left = evaluate(node.left)
            right = evaluate(node.right)

            if isinstance(node.op, ast.BitOr):
                return left | right
            if isinstance(node.op, ast.LShift):
                return left << right
            if isinstance(node.op, ast.RShift):
                return left >> right

        raise ValueError(f"Unsupported expression: {expression}")

    return evaluate(tree)


def parse_keycodes(text):
    values = {}
    keycodes = []
    modifiers = []

    for line in text.splitlines():
        match = re.match(
            r"\s*#define\s+(SDLK_[A-Z0-9_]+|SDL_KMOD_[A-Z0-9_]+)\s+(.+?)\s*$",
            line
        )

        if not match:
            continue

        name, expression = match.groups()

        try:
            value = parse_integer_expression(expression, values)
        except (ValueError, SyntaxError):
            continue

        values[name] = value

        if name.startswith("SDLK_"):
            keycodes.append((name.removeprefix("SDLK_"), value))
        else:
            modifiers.append((name.removeprefix("SDL_KMOD_"), value))

    if not keycodes:
        raise RuntimeError("No keycodes found")

    if not modifiers:
        raise RuntimeError("No modifiers found")

    return keycodes, modifiers


def parse_window_flags(text):
    values = {}
    windows = []

    for line in text.splitlines():
        match = re.match(
            r"\s*#define\s+(SDL_WINDOW_[A-Z0-9_]+)\s+(.+?)\s*$",
            line
        )

        if not match:
            continue

        name, expression = match.groups()

        try:
            value = parse_integer_expression(expression, values)
        except (ValueError, SyntaxError):
            continue

        values[name] = value
        windows.append((name.removeprefix("SDL_WINDOW_"), value))

    if not windows:
        raise RuntimeError("No window flags found")

    return windows


scancodes = parse_scancodes(read_header(scancode_source))
keycodes, modifiers = parse_keycodes(read_header(keycode_source))
windows = parse_window_flags(read_header(video_source))

lines = [
    "#pragma once",
    "",
    "// Automatically generated. Do not edit.",
    "",
    "// Scancodes"
]

for name, value in scancodes:
    lines.append(f"#define KEY_SCANCODE_{name} {value}")

lines.extend(["", "// Keycodes"])

for name, value in keycodes:
    lines.append(f"#define KEY_EVENT_{name} {value}")

lines.extend(["", "// Modifiers"])

for name, value in modifiers:
    lines.append(f"#define KEY_MOD_{name} {value}")

lines.extend(["", "// Window flags"])

for name, value in windows:
    lines.append(f"#define KEY_WINDOW_{name} {value}")

lines.append("")

output.parent.mkdir(parents=True, exist_ok=True)
output.write_text("\n".join(lines), encoding="utf-8")

print(
    f"Generated {len(scancodes)} scancodes, "
    f"{len(keycodes)} keycodes, "
    f"{len(modifiers)} modifiers, "
    f"and {len(windows)} window flags: {output}"
)