<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/serve/performance.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-600004d8aa2e"></a>
## `crates/hickory-cli/src/serve/performance.rs`

<a id="f-600004d8aa2e-action"></a>
### `action`

<storycode:copy id="f-600004d8aa2e-action">
use super::{
    LocalState,
    api::{ApiError, ApiResult},
};
use axum::{Json, extract::{Path, State}};
use serde_json::Value;
pub async fn action(
    State(state): State<LocalState>,
    Json(request): Json<crate::performance::Request>,
) -> ApiResult<Json<Value>> {
    crate::performance::dispatch(state.index.root(), request)
        .await
        .map(Json)
        .map_err(|e| ApiError::unprocessable(format!("{e:#}")))
}

pub async fn recording(
    State(state): State<LocalState>,
    Path(id): Path<String>,
) -> ApiResult<axum::response::Response> {
    let root = state.index.root().to_owned();
    let (recording, file) = tokio::task::spawn_blocking(move || {
        crate::performance::original_recording(&root, &id)
    }).await.map_err(|e| ApiError::unprocessable(e.to_string()))?
        .map_err(|e| ApiError::unprocessable(format!("{e:#}")))?;
    Ok(recording_response(recording, file))
}

fn recording_response(recording: crate::performance::RecordingArtifact, file: std::fs::File) -> axum::response::Response {
    use axum::{body::Body, http::header, response::IntoResponse};
    use tokio::io::AsyncReadExt;
    let stream = futures::stream::try_unfold(tokio::fs::File::from_std(file), |mut file| async move {
        let mut bytes = vec![0; 64 * 1024];
        let length = file.read(&mut bytes).await?;
        bytes.truncate(length);
        Ok::<_, std::io::Error>((length > 0).then_some((bytes, file)))
    });
    ([
        (header::CONTENT_TYPE, "application/octet-stream".to_string()),
        (header::CONTENT_LENGTH, recording.bytes.to_string()),
        (header::CONTENT_DISPOSITION, format!("attachment; filename=\"{}\"", recording.name)),
        (header::CACHE_CONTROL, "no-store".to_string()),
    ], Body::from_stream(stream)).into_response()
}

#[tokio::test]
async fn original_recording_http_response_downloads_the_binary() {
    use std::io::{Seek, SeekFrom, Write};
    let bytes = b"original\0recording";
    let mut file = tempfile::tempfile().unwrap();
    file.write_all(bytes).unwrap();
    file.seek(SeekFrom::Start(0)).unwrap();
    let response = recording_response(crate::performance::RecordingArtifact {
        name: "heap.gcdump".into(),
        bytes: bytes.len() as u64,
        sha256: String::new(),
    }, file);
    assert_eq!(response.headers()[axum::http::header::CONTENT_DISPOSITION],
        "attachment; filename=\"heap.gcdump\"");
    assert_eq!(response.headers()[axum::http::header::CACHE_CONTROL], "no-store");
    let received = axum::body::to_bytes(response.into_body(), 1024).await.unwrap();
    assert_eq!(received.as_ref(), bytes);
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/serve/performance.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/serve/performance.rs"><storycode:paste select="#f-600004d8aa2e-action"/></storycode:file>

</storycode:doc>
