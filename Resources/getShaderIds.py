#!/usr/bin/env python3

import json
import sys
import os

if len(sys.argv) != 2:
    print(f"Usage: {sys.argv[0]}  <json_file>", file=sys.stderr)
    sys.exit(1)
    
jsonFile = sys.argv[1]
data = {}
with open(jsonFile, "r", encoding="utf-8") as f:
    data = json.load(f)

shaderIds = [item["id"] for item in data if "id" in item]
print(",".join(shaderIds))