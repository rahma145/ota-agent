#!/bin/bash
set -e

HOST="http://localhost:8080"
AUTH="-u admin:admin"
GATEWAY_TOKEN="mon-secret-de-flotte-exemple"

echo "1. Activating GatewayToken..."
curl -s $AUTH -X PUT "$HOST/rest/v1/system/configs/authentication.gatewaytoken.key" \
  -H 'Content-Type: application/json' \
  -d "{\"value\":\"$GATEWAY_TOKEN\"}" -o /dev/null -w "  -> %{http_code}\n"

curl -s $AUTH -X PUT "$HOST/rest/v1/system/configs/authentication.gatewaytoken.enabled" \
  -H 'Content-Type: application/json' \
  -d '{"value":true}' -o /dev/null -w "  -> %{http_code}\n"

echo "2. Creating Target Filter (all targets)..."
FILTER_JSON=$(curl -s $AUTH -X POST "$HOST/rest/v1/targetfilters" \
  -H 'Content-Type: application/json' \
  -d '{"name":"all-targets","query":"name==*"}')

echo "$FILTER_JSON"
echo
echo "Terminated."