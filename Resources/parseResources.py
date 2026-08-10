#!/usr/bin/env python3

import json
import sys

if len(sys.argv) != 2:
    print(f"Usage: {sys.argv[0]} <json_file>", file=sys.stderr)
    sys.exit(1)
    
with open(sys.argv[1], "r", encoding="utf-8") as f:
    data = json.load(f)["frames"]
    
filenames = [item["filename"] for item in data if "filename" in item]

print("\",\"".join(filenames))