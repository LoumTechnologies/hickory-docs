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

pub async fn import_recording(
    State(state): State<LocalState>,
    Path(kind): Path<String>,
    headers: axum::http::HeaderMap,
    body: axum::body::Body,
) -> ApiResult<Json<Value>> {
    if headers.get(axum::http::header::CONTENT_TYPE).and_then(|value| value.to_str().ok()) != Some("application/octet-stream") {
        return Err(ApiError::unprocessable("Use application/octet-stream for an original recording"));
    }
    let root = state.index.root().to_owned();
    let (plan, file) = tokio::task::spawn_blocking(move || {
        crate::performance::begin_recording_import(&root, &kind)
    }).await.map_err(|e| ApiError::unprocessable(e.to_string()))?
        .map_err(|e| ApiError::unprocessable(format!("{e:#}")))?;
    write_recording_body(body, tokio::fs::File::from_std(file)).await?;
    plan.finish().await.map(Json).map_err(|e| ApiError::unprocessable(format!("{e:#}")))
}

async fn write_recording_body(body: axum::body::Body, mut output: tokio::fs::File) -> ApiResult<()> {
    use futures::StreamExt;
    use tokio::io::AsyncWriteExt;
    const LIMIT: usize = 128 * 1024 * 1024;
    let mut received = 0;
    let mut chunks = body.into_data_stream();
    while let Some(chunk) = chunks.next().await {
        let chunk = chunk.map_err(|e| ApiError::unprocessable(e.to_string()))?;
        if chunk.len() > LIMIT - received {
            return Err(ApiError::unprocessable("Recording upload exceeds 128 MiB"));
        }
        received += chunk.len();
        output.write_all(&chunk).await.map_err(|e| ApiError::unprocessable(e.to_string()))?;
    }
    output.flush().await.map_err(|e| ApiError::unprocessable(e.to_string()))?;
    Ok(())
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
async fn recording_import_stream_preserves_chunks_without_text_decoding() {
    use std::io::{Read, Seek, SeekFrom};
    let mut received = tempfile::tempfile().unwrap();
    let chunks = futures::stream::iter([
        Ok::<_, std::io::Error>(axum::body::Bytes::from_static(b"FLR\0")),
        Ok::<_, std::io::Error>(axum::body::Bytes::from_static(b"\xff\x01")),
    ]);
    write_recording_body(axum::body::Body::from_stream(chunks),
        tokio::fs::File::from_std(received.try_clone().unwrap())).await.unwrap();
    received.seek(SeekFrom::Start(0)).unwrap();
    let mut bytes = Vec::new();
    received.read_to_end(&mut bytes).unwrap();
    assert_eq!(bytes.as_slice(), b"FLR\0\xff\x01");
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
