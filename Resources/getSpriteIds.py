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

atlasesData = resourcesData["Atlas"]
texturesData = resourcesData["Texture"]
atlasFilenames = [resourcesDir + item["json_path"] for key, item in atlasesData.items()]
ids = []
for key in texturesData.keys():
    if ids.count(key) == 0:
        ids.append(key)


for atlasFilename in atlasFilenames:
    atlasData = {}
    with open(atlasFilename, "r", encoding="utf-8") as f:
        atlasData = json.load(f)

    for key in atlasData["frames"]:
        if ids.count(key["filename"]) == 0:
            ids.append(key["filename"])

        

print("\",\"".join(ids))