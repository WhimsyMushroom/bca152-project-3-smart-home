$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$envFile = Join-Path $projectRoot 'cloud\.env'
$composeFile = Join-Path $projectRoot 'cloud\compose.yaml'

if (-not (Test-Path -LiteralPath $envFile)) {
    throw 'Create cloud/.env from cloud/.env.example and set MQTT_USERNAME and MQTT_PASSWORD first.'
}

$setupCommand = 'mosquitto_passwd -b -c /mosquitto/passwd/passwords "$MQTT_USERNAME" "$MQTT_PASSWORD" && chown 1883:1883 /mosquitto/passwd/passwords && chmod 640 /mosquitto/passwd/passwords'
docker compose --env-file $envFile -f $composeFile run --rm --user root --entrypoint sh broker -c $setupCommand
if ($LASTEXITCODE -ne 0) {
    throw 'Could not create the Mosquitto password file.'
}

Write-Host 'Mosquitto credentials initialized. Start services with cloud/compose.yaml.'

