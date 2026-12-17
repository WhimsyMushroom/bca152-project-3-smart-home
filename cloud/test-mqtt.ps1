param(
    [Parameter(Mandatory = $true)][string]$BrokerHost,
    [Parameter(Mandatory = $true)][string]$Username,
    [Parameter(Mandatory = $true)][string]$Password,
    [Parameter(Mandatory = $true)][string]$Topic
)

$payload = Read-Host 'Payload to publish (unlock or lock)'
docker run --rm eclipse-mosquitto:2.1.4-alpine mosquitto_pub -h $BrokerHost -p 1883 -u $Username -P $Password -t $Topic -m $payload -q 1

