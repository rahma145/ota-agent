#!/bin/bash
set -e

VERSION="$1"
BUNDLE="$2"

if [ -z "$VERSION" ] || [ -z "$BUNDLE" ]; then
    echo "Usage: $0 <version> <chemin_du_bundle>"
    exit 1
fi

HOST="http://localhost:8080"
AUTH="-u admin:admin"

echo "1. Creating the Software Module ($VERSION)..."
SM_JSON=$(curl -s $AUTH -X POST "$HOST/rest/v1/softwaremodules" \
  -H 'Content-Type: application/json' \
  -d "[{\"name\":\"my-update\",\"version\":\"$VERSION\",\"type\":\"os\"}]")
echo "$SM_JSON"
SM_ID=$(echo "$SM_JSON" | grep -o '"id":[0-9]*' | head -1 | cut -d: -f2)
echo "  -> SM_ID = $SM_ID"

echo "2. Uploading the bundle..."
curl -s $AUTH -X POST "$HOST/rest/v1/softwaremodules/$SM_ID/artifacts" \
  -F "file=@$BUNDLE" -o /dev/null -w "  -> %{http_code}\n"

echo "3. Creating the Distribution Set ($VERSION)..."
DS_JSON=$(curl -s $AUTH -X POST "$HOST/rest/v1/distributionsets" \
  -H 'Content-Type: application/json' \
  -d "[{\"name\":\"my-dist\",\"version\":\"$VERSION\",\"type\":\"os\"}]")
echo "$DS_JSON"
DS_ID=$(echo "$DS_JSON" | grep -o '"id":[0-9]*' | head -1 | cut -d: -f2)
echo "  -> DS_ID = $DS_ID"

echo "4. Associating the Software Module to the Distribution Set..."
curl -s $AUTH -X POST "$HOST/rest/v1/distributionsets/$DS_ID/assignedSM" \
  -H 'Content-Type: application/json' \
  -d "[{\"id\":$SM_ID}]" -o /dev/null -w "  -> %{http_code}\n"

echo "5. Associating the filter (all-targets) to the new Distribution Set..."
FILTER_ID=$(curl -s $AUTH "$HOST/rest/v1/targetfilters?q=name==all-targets" \
  | python3 -c "import sys,json; print(json.load(sys.stdin)['content'][0]['id'])")
curl -s $AUTH -X POST "$HOST/rest/v1/targetfilters/$FILTER_ID/autoAssignDS" \
  -H 'Content-Type: application/json' \
  -d "{\"id\":$DS_ID,\"type\":\"forced\"}" -o /dev/null -w "  -> %{http_code}\n"

echo
echo "Publication Terminated (version $VERSION)."