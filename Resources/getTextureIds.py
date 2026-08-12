#!/usr/bin/env python3

import json
import sys
import os

if len(sys.argv) != 2:
    print(f"Usage: {sys.argv[0]}  <json_file>", file=sys.stderr)
    sys.exit(1)
    
resourcesDir = sys.argv[1]
resourcesJsonFile = resourcesDir + "Resources.json"
resourcesData = {}
with open(resourcesJsonFile, "r", encoding="utf-8") as f:
    resourcesData  = json.load(f)

texturesData = resourcesData["Texture"]
ids = [key for key, item in texturesData.items()]

atlasesData = resourcesData["Atlas"]

for key in atlasesData.keys():
    ids.append(key)

print(",".join(ids))