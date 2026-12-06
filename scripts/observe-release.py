#!/usr/bin/env python3
"""Read customer release telemetry and retain a scoped Hickory observation."""

import argparse
from contextlib import contextmanager
from datetime import datetime, timezone
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import re
import sys
import tempfile
from urllib.error import HTTPError, URLError
from urllib.parse import urlencode, urlsplit
from urllib.request import HTTPRedirectHandler, Request, build_opener
import uuid

LIMIT = 1024 * 1024
JOURNAL = ".hick-release-review.json"
SCHEMA = 1


def digest(raw):
    return sha256(raw).hexdigest()


def encoded(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), allow_nan=False).encode()


def clock():
    return int(datetime.now(timezone.utc).timestamp() * 1000)


def epoch(value):
    when = datetime.fromisoformat(value.replace("Z", "+00:00"))
    if when.utcoffset() is None or when.microsecond:
        raise ValueError("Use explicit time zones and whole seconds")
    return int(when.timestamp()) * 1000


def utc(ms):
    return datetime.fromtimestamp(ms / 1000, timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def atom(value, pattern=r"[A-Za-z0-9_.@:/+\-]{1,160}"):
    if not isinstance(value, str) or not re.fullmatch(pattern, value):
        raise ValueError("Invalid provider resource, version or environment identifier")
    return value


def positive(value):
    return atom(str(value), r"[1-9][0-9]{0,15}")


def safe_https(value):
    link = urlsplit(value)
    if link.scheme != "https" or not link.hostname or link.username or link.password:
        raise ValueError("Expected a credential-free HTTPS release link")
    return value


def count(value):
    if type(value) is not int or value < 0:
        raise ValueError("Provider did not return one aggregate count")
    return {"count": value}


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        # API credentials are scoped to the selected provider origin.
        return None


def read_json(url, headers, body=None):
    request = Request(url, data=encoded(body) if body is not None else None, headers={
        "Accept": "application/json", "Content-Type": "application/json", **headers,
    })
    with build_opener(NoRedirect()).open(request, timeout=20) as response:
        raw = response.read(LIMIT + 1)
    if len(raw) > LIMIT:
        raise ValueError("Provider response exceeds the retained aggregate limit")
    return json.loads(raw)


def key(keys, name):
    value = keys.get(name)
    if not value or not re.fullmatch(r"[!-~]{1,2048}", value):
        raise ValueError("No usable read credential configured for this provider")
    return value


def only(rows):
    if not isinstance(rows, list) or len(rows) != 1:
        raise ValueError("Provider result is missing or ambiguous")
    return rows[0]


def posthog(query, deployment, window, keys, request):
    region = query["site"]
    host = {"us": "us.posthog.com", "eu": "eu.posthog.com"}[region]
    project = positive(query["project"])
    event = atom(query["event"])
    release, environment = deployment["provider_release"], deployment["environment"]
    start, end = [utc(bound).replace("T", " ").removesuffix("Z") for bound in window]
    statement = (
        f"SELECT count() FROM events WHERE event = '{event}' "
        f"AND properties.release = '{release}' AND properties.environment = '{environment}' "
        f"AND timestamp >= toDateTime('{start}', 'UTC') AND timestamp < toDateTime('{end}', 'UTC')"
    )
    response = request(f"https://{host}/api/projects/{project}/query/",
        {"Authorization": "Bearer " + key(keys, "HICKORY_POSTHOG_READ_KEY")},
        {"query": {"kind": "HogQLQuery", "query": statement}})
    if response.get("error") or response.get("hasMore"):
        raise ValueError("PostHog returned an incomplete aggregate")
    return count(only(only(response["results"]))), f"https://{host}/project/{project}/events"


def sentry(query, deployment, window, keys, request):
    host = {"us": "sentry.io", "eu": "de.sentry.io"}[query["site"]]
    org = atom(query["organization"], r"[A-Za-z0-9_-]{1,100}")
    project = positive(query["project"])
    start, end = map(utc, window)
    params = urlencode({
        "dataset": "errors", "field": "count()", "project": project, "start": start,
        "end": end, "environment": deployment["environment"],
        "query": f'release:"{deployment["provider_release"]}"',
    })
    response = request(f"https://{host}/api/0/organizations/{org}/events/?{params}",
        {"Authorization": "Bearer " + key(keys, "HICKORY_SENTRY_READ_TOKEN")})
    if response.get("meta", {}).get("isPartial"):
        raise ValueError("Sentry returned partial results")
    link = f"https://{org}.sentry.io/organizations/{org}/discover/results/?{params}"
    return count(only(response["data"])["count()"]), link


def datadog(query, deployment, window, keys, request):
    api, app = {
        "us1": ("api.datadoghq.com", "app.datadoghq.com"),
        "eu": ("api.datadoghq.eu", "app.datadoghq.eu"),
        "us3": ("api.us3.datadoghq.com", "us3.datadoghq.com"),
        "us5": ("api.us5.datadoghq.com", "us5.datadoghq.com"),
    }[query["site"]]
    metric = atom(query["metric"], r"[A-Za-z][A-Za-z0-9_.]{0,159}")
    service = atom(query["service"])
    release = atom(deployment["provider_release"], r"[a-z0-9_.\-]{1,160}")
    environment = atom(deployment["environment"], r"[a-z0-9_.\-]{1,160}")
    tags = f"service:{service},env:{environment},version:{release}"
    expression = f"avg:{metric}{{{tags}}}"
    start, end = window
    params = urlencode({"from": start // 1000, "to": end // 1000, "query": expression})
    result = request(f"https://{api}/api/v1/query?{params}", {
        "DD-API-KEY": key(keys, "HICKORY_DATADOG_API_KEY"),
        "DD-APPLICATION-KEY": key(keys, "HICKORY_DATADOG_READ_KEY"),
    })
    if result.get("status") != "ok":
        raise ValueError("Datadog did not return a complete series")
    series = only(result["series"])
    returned_scope = set(series.get("scope", "").split(",")) | set(series.get("tag_set", []))
    if series.get("metric") != metric or not set(tags.split(",")).issubset(returned_scope):
        raise ValueError("Datadog did not confirm the requested series scope")
    points = []
    for timestamp, value in series["pointlist"]:
        if start <= timestamp < end and value is not None:
            if type(value) not in (int, float) or not math.isfinite(value):
                raise ValueError("Invalid Datadog sample")
            points.append(value)
    if not points:
        raise ValueError("No samples in the selected Datadog window")
    return {"samples": len(points), "mean": math.fsum(points) / len(points)},         f"https://{app}/metric/explorer?{urlencode({'exp_metric': metric, 'exp_scope': tags})}"


def newrelic(query, deployment, window, keys, request):
    api, host = {"us": ("api.newrelic.com", "one.newrelic.com"),
                 "eu": ("api.eu.newrelic.com", "one.eu.newrelic.com")}[query["site"]]
    account = positive(query["account"])
    application = atom(query["application"])
    start, end = map(utc, window)
    release, environment = deployment["provider_release"], deployment["environment"]
    statement = (
        f"SELECT count(*) AS event_count FROM Transaction WHERE appName = '{application}' "
        f"AND release = '{release}' AND environment = '{environment}' "
        f"SINCE '{start}' UNTIL '{end}'"
    )
    result = request(f"https://{api}/graphql", {"API-Key": key(keys, "HICKORY_NEW_RELIC_READ_KEY")}, {
        "query": "query($account: Int!, $nrql: Nrql!) { actor { account(id: $account) { nrql(query: $nrql) { results } } } }",
        "variables": {"account": int(account), "nrql": statement},
    })
    if result.get("errors"):
        raise ValueError("NerdGraph rejected the query")
    values = result["data"]["actor"]["account"]["nrql"]["results"]
    return count(only(values)["event_count"]), f"https://{host}/launcher/nr1-core.explorer?account={account}"


ADAPTERS = {
    "posthog": (posthog, ("project", "event")),
    "sentry": (sentry, ("organization", "project")),
    "datadog": (datadog, ("service", "metric")),
    "newrelic": (newrelic, ("account", "application")),
}


def version(identity, revision):
    return {"id": identity, "revision": revision}


def saved(root, name):
    path = (root / name).resolve()
    if not path.is_relative_to(root) or not path.is_file():
        raise ValueError("Expected a saved file inside the workspace")
    with path.open("rb") as stream:
        data = stream.read(LIMIT + 1)
    if len(data) > LIMIT:
        raise ValueError("Saved query or mapping exceeds the review limit")
    return data


def select_mapping(query, registry, fields):
    if registry.get("schema_version") != SCHEMA or not isinstance(registry.get("deployments"), list):
        raise ValueError("Unsupported deployment mapping")
    matching = [row for row in registry["deployments"]
                if row["id"] == query["deployment"] and row["provider"] == query["provider"]
                and row["site"] == query["site"] and row["environment"] == query["environment"]
                and row["resource"] == {field: query[field] for field in fields}]
    if len(matching) != 1:
        return None
    chosen = matching[0]
    atom(chosen["artifact_sha256"], r"[a-f0-9]{64}")
    atom(chosen["provider_release"])
    atom(chosen["revision"])
    safe_https(chosen["link"])
    return chosen


def observe(root, query_file, mapping_file, keys, request=read_json):
    query_bytes = saved(root, query_file)
    query = json.loads(query_bytes)
    if query.get("schema_version") != SCHEMA:
        raise ValueError("Unsupported saved release query")
    adapter, fields = ADAPTERS[query["provider"]]
    for field in ("id", "criterion", "deployment", "environment"):
        atom(query[field])
    document = query["document"]
    source = saved(root, document)
    if (root / document).resolve().relative_to(root).as_posix() != document:
        raise ValueError("Use the exact workspace-relative criterion document")
    window = tuple(epoch(query[field]) for field in ("from", "until"))
    if not 0 <= window[0] < window[1] <= clock():
        raise ValueError("Observe a completed, non-empty time window")
    entry = {"target": query["criterion"], "document": document, "query": query["id"]}
    mapping_path = (root / mapping_file).resolve()
    if mapping_path.is_relative_to(root) and not mapping_path.exists():
        return entry, None, None, "Release mapping is missing or ambiguous"
    selected = select_mapping(query, json.loads(saved(root, mapping_file)), fields)
    if selected is None:
        return entry, None, None, "Release mapping is missing or ambiguous"
    if window[0] < epoch(selected["deployed_at"]):
        return entry, None, None, "The selected window starts before the mapped deployment"

    started = clock()
    inputs_sha = digest(encoded([digest(query_bytes), selected]))
    provider = query["provider"]
    stage = version("release/" + query["id"], "1")
    policy = version("release-telemetry-review", "1")
    candidate = {
        "kind": "deployment", "deployment": version(selected["id"], selected["revision"]),
        "artifact_sha256": selected["artifact_sha256"],
    }
    binding = {
        "criterion": {
            "id": query["criterion"],
            "source": {"document": document, "sha256": digest(source), "fragment": query.get("fragment", query["criterion"])},
        },
        "candidate": candidate, "stage": stage, "verifier": version(query["id"], digest(query_bytes)),
        "environment": version(selected["environment"], selected["revision"]),
        "inputs_sha256": inputs_sha,
        "scope": {
            "resource": f"{provider}/{query['site']}/"
                        + "/".join(f"{field}={query[field]}" for field in fields)
                        + f" · release {selected['provider_release']}",
            "window_unix_ms": {"start": window[0], "end": window[1]},
        },
    }
    links = [{"uri": selected["link"], "revision": selected["artifact_sha256"], "visibility": "restricted"}]
    try:
        value, provider_link = adapter(query, selected, window, keys, request)
        links.append({"uri": safe_https(provider_link), "revision": inputs_sha, "visibility": "restricted"})
        measurement = {
            "kind": "signal", "value": value,
            "reason": "Provider aggregate from application-reported telemetry",
        }
        reason = "signal_only"
    except (HTTPError, URLError, TimeoutError, ValueError, TypeError, KeyError, OverflowError):
        # Do not retain error bodies, credentials, individual events or raw provider payloads.
        measurement = {
            "kind": "unknown",
            "reason": "Provider credentials, access or scoped aggregate unavailable",
        }
        reason = "observer_unknown"
    stamp = clock()
    attempt = uuid.uuid4().hex
    receipt = {
        "schema_version": SCHEMA, "id": attempt, "binding": binding, "policy": policy,
        "observer": {"kind": "provider", "id": provider},
        "run": version("customer-release-observer", attempt), "started_unix_ms": started,
        "finished_unix_ms": stamp, "observation": measurement, "artifacts": links,
    }
    receipt_text = encoded(receipt).decode()
    decision = {
        "schema_version": SCHEMA, "policy": policy,
        "approved_by": {"kind": "host", "id": "release-review-exporter"},
        "at_unix_ms": stamp, "candidate": candidate, "may_advance": False,
        "stages": [{
            "binding": binding, "expectation": {"kind": "equals", "value": None},
            "status": "unknown", "reason": reason,
            "receipt": {"id": attempt, "sha256": digest(receipt_text.encode())},
        }],
    }
    return entry, decision, receipt_text, None


@contextmanager
def journal_lock(root):
    # Serialize refreshes in the customer runner. The lock remains reusable
    # after a crash; each commit uses atomic rename in the same directory.
    path = root / (JOURNAL + ".lock")
    if path.is_symlink():
        raise ValueError("Refusing a symlinked release review lock")
    with path.open("a+b") as lock:
        if os.name == "nt":
            import msvcrt
            lock.seek(0)
            msvcrt.locking(lock.fileno(), msvcrt.LK_LOCK, 1)
        else:
            import fcntl
            fcntl.flock(lock, fcntl.LOCK_EX)
        yield


def retain(root, context, selected, receipt, notice):
    path = root / JOURNAL
    with journal_lock(root):
        if path.is_symlink():
            raise ValueError("Refusing a symlinked release review journal")
        if path.exists():
            journal = json.loads(saved(root, JOURNAL))
            if journal.get("schema_version") != SCHEMA:
                raise ValueError("Unsupported release review journal")
        else:
            journal = {"schema_version": SCHEMA, "readings": []}
        reading = next((item for item in journal["readings"]
                        if all(item[field] == value for field, value in context.items())), None)
        if reading is None:
            reading = {**context, "review": {"schema_version": SCHEMA, "selected": None, "history": [], "receipts": []}}
            journal["readings"].append(reading)
        review = reading["review"]
        if review["selected"] is not None:
            review["history"].insert(0, review["selected"])
        review["selected"] = selected
        if receipt is not None:
            review["receipts"].append(receipt)
        reading["notice"] = notice
        data = encoded(journal)
        if len(data) > LIMIT:
            raise ValueError("Release review exceeds 1 MiB; archive a copy before starting a new journal")
        fd, temporary = tempfile.mkstemp(prefix=JOURNAL + ".", dir=root)
        try:
            with os.fdopen(fd, "wb") as stream:
                stream.write(data)
            os.replace(temporary, path)
        finally:
            if os.path.exists(temporary):
                os.unlink(temporary)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path.cwd())
    parser.add_argument("--query", required=True, help="Saved query file relative to the workspace")
    parser.add_argument("--deployments", required=True, help="Customer deployment map relative to the workspace")
    args = parser.parse_args()
    root = args.root.resolve(strict=True)
    entry, decision, receipt, notice = observe(root, args.query, args.deployments, os.environ)
    retain(root, entry, decision, receipt, notice)
    print(json.dumps({"journal": JOURNAL, "criterion": entry["target"], "query": entry["query"],
                      "status": "unknown" if notice or json.loads(receipt)["observation"]["kind"] == "unknown" else "observed",
                      "reason": notice}))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, AttributeError, TypeError) as error:
        print(f"Release observation refused: {error}", file=sys.stderr)
        sys.exit(1)
