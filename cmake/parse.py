
#!/usr/bin/env python3

from dataclasses import dataclass, field
import os
import sys


@dataclass
class ModuleConfig:
	path: str = ""
	id: str = ""
	short_name: str = ""
	version: str = ""
	deps: list[str] = field(default_factory=list)


def parse_config(path: str) -> ModuleConfig:
	cfg = ModuleConfig(path=os.path.dirname(path))

	if not os.path.exists(path):
		raise FileNotFoundError(path)

	with open(path, "r", encoding="utf-8") as f:
		for line in f:
			line = line.strip()

			if not line or line.startswith("#") or "=" not in line:
				continue

			key, value = line.split("=", 1)
			key = key.strip()
			value = value.strip()

			if key == "ID":
				cfg.id = value
			elif key == "SHORT_NAME":
				cfg.short_name = value
			elif key == "VERSION":
				cfg.version = value
			elif key == "DEPS":
				cfg.deps = [
					d.strip()
					for d in value.split(",")
					if d.strip()
				]

	return cfg


if __name__ == "__main__":
	if len(sys.argv) != 3:
		sys.exit("Usage: parse.py <module_path> <field>")

	conf = parse_config(os.path.join(sys.argv[1], "config.txt"))
	requested = sys.argv[2]

	fields = {
		"id": conf.id,
		"version": conf.version,
		"short_name": conf.short_name,
		"deps": ";".join(conf.deps),
	}

	if requested == "all":
		print(
			f"{conf.id or '-'}\t"
			f"{conf.version or '-'}\t"
			f"{conf.short_name or '-'}\t"
			f"{';'.join(conf.deps) or '-'}"
		)
	elif requested in fields:
		print(fields[requested])
	else:
		sys.exit(f"Unknown field: {requested}")
