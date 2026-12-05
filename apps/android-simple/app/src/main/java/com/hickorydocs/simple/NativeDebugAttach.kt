package com.hickorydocs.simple
import org.json.JSONObject
internal sealed class NativeAttachProfile {
 open val port: Int? get() = null
 abstract val targetLabel: String
 val notice get() = "Attach · $targetLabel · external source revision unverified"
 data class Endpoint(override val port: Int) : NativeAttachProfile() {
  override val targetLabel get() = "loopback port $port"
 }
 data class LocalProcess(val pid: Long, val language: String) : NativeAttachProfile() {
  override val targetLabel get() = "local PID $pid · $language"
 }
}
internal fun nativeAttachProfile(profile:JSONObject):NativeAttachProfile? {
 if(!profile.has("attach"))return null
 val value=profile.get("attach") as? JSONObject ?: error("Malformed Attach profile; no debugger request was sent.")
 if(value.has("pid")) {
  val pid=(value.get("pid") as? Number)?.toString()?.toLongOrNull()
  val language=value.get("language") as? String
  check(pid!=null && pid in 1L..0xffffffffL && !language.isNullOrEmpty() && !value.has("port") && !value.has("arguments")) {
   "Attach requires a local PID and language."
  }
  return NativeAttachProfile.LocalProcess(pid, language)
 }
 val number=(value.get("port") as? Number)?.toString()?.toIntOrNull() ?: error("Attach profile has no canonical loopback port.")
 check(number in 1..65535 && !value.has("language")){"Attach requires a valid loopback port."}
 check(value.get("arguments") is JSONObject){"Attach profile arguments are unavailable."}
 return NativeAttachProfile.Endpoint(number)
}
internal fun nativeDebugProfileLabel(profile:JSONObject):String =
 (if(nativeAttachProfile(profile)!=null)"Attach " else "Debug ")+profile.getString("name")
