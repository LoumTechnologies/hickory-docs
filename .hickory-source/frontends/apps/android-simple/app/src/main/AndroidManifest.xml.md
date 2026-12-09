<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Allow explicit connections to a workspace server

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

This comparison app connects to a user-entered engine address, including HTTP on local development hosts. It requests no filesystem permission and embeds no provider keys. Handle appearance configuration changes in the existing Activity so Compose
can update its palette in place while the editor keeps its state.
The activity inherits the Hickory Docs label for Android's system UI.

<ui:copy id="simple-edf5034e37-0">
<manifest xmlns:android="http://schemas.android.com/apk/res/android">
    <uses-permission android:name="android.permission.INTERNET" />
    <application android:label="Hickory Docs" android:theme="@android:style/Theme.Material.Light.NoActionBar" android:usesCleartextTraffic="true" android:allowBackup="false" android:supportsRtl="true">
        <provider android:name="androidx.core.content.FileProvider"
            android:authorities="${applicationId}.agent-camera" android:exported="false" android:grantUriPermissions="true">
            <meta-data android:name="android.support.FILE_PROVIDER_PATHS" android:resource="@xml/agent_camera_paths" />
        </provider>
        <activity android:name=".MainActivity" android:exported="true" android:configChanges="orientation|screenSize|keyboardHidden|uiMode" android:windowSoftInputMode="adjustResize">
            <intent-filter><action android:name="android.intent.action.MAIN" /><category android:name="android.intent.category.LAUNCHER" /></intent-filter>
        </activity>
    </application>
</manifest>
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/android-simple/app/src/main/AndroidManifest.xml"><ui:paste select="#simple-edf5034e37-0"/></ui:file>

## `apps/android-simple/app/src/main/res/xml/agent_camera_paths.xml`

Camera grants are scoped to the dedicated capture directory.

<ui:copy id="android-agent-media-camera-paths">
<paths xmlns:android="http://schemas.android.com/apk/res/android">
    <cache-path name="agent-camera" path="camera/" />
</paths>
</ui:copy>
<ui:file path="apps/android-simple/app/src/main/res/xml/agent_camera_paths.xml"><ui:paste select="#android-agent-media-camera-paths"/></ui:file>

</ui:doc>
