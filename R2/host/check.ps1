param([string]$JavaHome=$env:JAVA_HOME)
$ErrorActionPreference='Stop'
if(!$JavaHome){$JavaHome="$env:USERPROFILE/.jdks/jbr-21.0.11"}
Push-Location (Split-Path -Parent $PSScriptRoot)
try{
    npm.cmd test
    if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
    $out=New-Item -ItemType Directory -Path host/build -Force
    gcc -std=c11 -Wall -Wextra -Werror -Wpedantic host/test_body.c body/logic.c -o "$out/body-test.exe"
    if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
    & "$out/body-test.exe"
    if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
    $shared='shared'
    gcc -std=c11 -Wall -Wextra -Werror -Wpedantic "-I$shared/include" host/body_peer.c body/logic.c "$shared/src/protocol.c" -o "$out/body-peer.exe"
    if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
    node host/bench.mjs "$out/body-peer.exe"
    if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
    gcc -std=c11 -Wall -Wextra -Werror -Wpedantic host/reader_peer.c access/main/reader.c -o "$out/reader.exe"
    if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
    & "$JavaHome/bin/javac.exe" -encoding UTF-8 -d $out android/app/src/main/java/com/autokeylite/r2/CardProtocol.java host/CardPeer.java
    if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
    node host/interop.mjs "$JavaHome/bin/java.exe" $out "$out/reader.exe" "$out/body-peer.exe"
    exit $LASTEXITCODE
}finally{Pop-Location}
