param([string]$EmulatorSerial)
$ErrorActionPreference='Stop'
if(!$env:JAVA_HOME){$env:JAVA_HOME="$env:USERPROFILE/.jdks/jbr-21.0.11"}
if(!$env:ANDROID_HOME){$env:ANDROID_HOME="$env:LOCALAPPDATA/Android/Sdk"}
Push-Location (Split-Path -Parent $PSScriptRoot)
try{
    & powershell -NoProfile -ExecutionPolicy Bypass -File host/check.ps1
    if($LASTEXITCODE){throw 'Host tests failed'}
    & powershell -NoProfile -ExecutionPolicy Bypass -File body/build.ps1
    if($LASTEXITCODE){throw 'Body build failed'}
    & powershell -NoProfile -ExecutionPolicy Bypass -File access/build.ps1
    if($LASTEXITCODE){throw 'Access build failed'}
    & npm.cmd run android
    if($LASTEXITCODE){throw 'Capacitor sync failed'}
    & android/gradlew.bat -p android :app:assembleDebug :app:assembleDebugAndroidTest
    if($LASTEXITCODE){throw 'Android build failed'}
    if($EmulatorSerial){
        if($EmulatorSerial -notmatch '^emulator-[0-9]+$'){throw 'Expected an emulator serial'}
        $adb=Join-Path $env:ANDROID_HOME 'platform-tools/adb.exe'
        & $adb -s $EmulatorSerial install -r android/app/build/outputs/apk/debug/app-debug.apk
        if($LASTEXITCODE){throw 'APK install failed'}
        & $adb -s $EmulatorSerial install -t -r android/app/build/outputs/apk/androidTest/debug/app-debug-androidTest.apk
        if($LASTEXITCODE){throw 'Test APK install failed'}
        $evidence=& $adb -s $EmulatorSerial shell am instrument -w com.autokeylite.r2.test/com.autokeylite.r2.R2Instrumentation
        $evidence
        if($LASTEXITCODE -or !($evidence -match 'evidence=PASS') -or !($evidence -match 'INSTRUMENTATION_CODE: -1')){throw 'Instrumentation failed'}
    }
}finally{Pop-Location}
