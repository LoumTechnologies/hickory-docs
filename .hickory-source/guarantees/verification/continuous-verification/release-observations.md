<book:doc xmlns:book="http://www.hickorydocs.com/1.0">
# Read an observation for a deployed artifact

For maintainers connecting a release criterion to data in their own
observability account. Use a saved query and an explicit deployment mapping
from the customer's release process. The runner reads only the selected
provider and keeps its credential out of source, receipts and browser links.

## Bind the saved query and deployment

Use ordinary JSON constructed in the criterion document or saved with its
existing source relationship. Set `id` to the test node ID used by the
criterion's `verifies` relationship. Anchor that node to the complete saved
query file to let Coverage open it beside the criterion, including before the
first observation. In the criterion's Verification reading, use **Open saved
query**, edit the file in the ordinary editor, and update the whole-file
anchor when you change the saved query revision.

```json
{
  "schema_version": 1,
  "id": "release-outcomes",
  "criterion": "release-download",
  "document": "release.md",
  "deployment": "delivery-41",
  "provider": "posthog",
  "site": "us",
  "project": 1234,
  "event": "install_finished",
  "environment": "staging",
  "from": "2026-11-28T10:00:00Z",
  "until": "2026-11-28T11:00:00Z"
}
```

Use an explicit deployment from the customer release process. The resource
object uses the same provider fields as the saved query. Its provider release
value is the label recorded in telemetry for this exact shipped artifact.

```json
{
  "schema_version": 1,
  "deployments": [{
    "id": "delivery-41",
    "revision": "candidate-41",
    "artifact_sha256": "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
    "provider": "posthog",
    "site": "us",
    "resource": {"project": 1234, "event": "install_finished"},
    "environment": "staging",
    "provider_release": "2026.11.28",
    "deployed_at": "2026-11-28T10:00:00Z",
    "link": "https://example.com/releases/delivery-41"
  }]
}
```

Only the selected provider needs credentials, passed from the customer
runner's credential store. Give PostHog's personal key the project query read
scope. Give the other providers read access for the named resource and query
endpoint. Retain aggregate results and links in the local review journal
`.hick-release-review.json`. Ignore that file and its lock in Git. A refresh
keeps the previous receipt and selects the new observation for that query.
An unavailable mapping leaves an inspectable reason and keeps earlier
attempts historical.

```sh
python3 scripts/observe-release.py --query release-query.json --deployments deployments.json
```

### Use the Hickory landing page for the PostHog pilot

The existing site deployment labels its existing `landing_viewed` event at the
canonical `/site` landing page with the Actions build attempt and deployment environment.
The `release-observation.json` file shipped with that deployment identifies the
source revision, provider release label, and SHA-256 of the landing page response
body. Confirm that digest against the served landing page before using it as the
mapped artifact. The digest covers the landing page HTML and its references to
bundled assets. Use the actual Pages deployment date and its immutable URL for
`deployed_at` and `link` in the deployment map. Then use `landing_viewed` and
the site's existing PostHog project for the resource. Keep the query window
after that deployment became available.

The tags add deployment metadata to the site's existing capture. The existing
PostHog write key and Do Not Track handling still govern delivery. Local builds
omit the release manifest and replaying deployed files on another origin does
not attach this deployment label.

## Query only the mapped provider resource

Use bounded responses and refuse redirects so credentials stay scoped to
the named provider origin. Generate the query from validated resource IDs,
release labels, environment and the saved time range. Treat provider
aggregate results as application-reported signals in the shared receipt,
with no promotion credit.

| Provider | Resource fields and credential keys | API |
| --- | --- | --- |
| PostHog | `project`, `event`, `HICKORY_POSTHOG_READ_KEY` | [Query API](https://posthog.com/docs/sql#query-api) |
| Sentry | `organization`, `project`, `HICKORY_SENTRY_READ_TOKEN` | [Explore errors](https://docs.sentry.io/api/explore/query-explore-events-in-table-format/) |
| Datadog | `service`, `metric`, `HICKORY_DATADOG_API_KEY`, `HICKORY_DATADOG_READ_KEY` | [Timeseries query](https://docs.datadoghq.com/api/latest/metrics/query-timeseries-points/) |
| New Relic | `account`, `application`, `HICKORY_NEW_RELIC_READ_KEY` | [NerdGraph NRQL](https://docs.newrelic.com/docs/apis/nerdgraph/examples/nerdgraph-nrql-tutorial/) |

<book:copy id="cv-provider-adapters">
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
</book:copy>

## Retain the observation and its source links

Bind the receipt to the exact query bytes and selected deployment. Include
the credential-free release and provider links. Keep the provider error
payload out of the report, and represent a failed lookup as unknown.
Writer serialization and atomic replacement keep concurrent refreshes from
dropping a previous receipt.

<book:copy id="cv-release-journal">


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
</book:copy>

<book:file path="scripts/observe-release.py"><book:paste select="#cv-provider-adapters"/><book:paste select="#cv-release-journal"/></book:file>

## Exercise the provider boundary and revision binding

The fixture checks the outbound resource and release scope for each of the
four read APIs. It also covers a real count of zero, a refresh that preserves
earlier observations, an ambiguous mapping, and an unavailable provider.

Run `python3 scripts/test-observe-release.py`.

<book:copy id="cv-release-provider-tests">
# Guarantee: .hickory-source/guarantees/verification/continuous-verification/release-observations.md
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from urllib.parse import parse_qs, urlsplit

spec = importlib.util.spec_from_file_location("release_reader", Path(__file__).with_name("observe-release.py"))
reader = importlib.util.module_from_spec(spec)
spec.loader.exec_module(reader)


class ReleaseObservationTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name).resolve()
        (self.root/"release.md").write_text("## Verify release outcomes\n", encoding="utf-8")
        self.credentials = {name: "fixture-read-key" for name in (
            "HICKORY_POSTHOG_READ_KEY", "HICKORY_SENTRY_READ_TOKEN",
            "HICKORY_DATADOG_API_KEY", "HICKORY_DATADOG_READ_KEY", "HICKORY_NEW_RELIC_READ_KEY",
        )}

    def setup_query(self, provider, site, resource):
        query = dict(schema_version=1,id="release-outcomes",criterion="release",
                     document="release.md",deployment="ship-41",provider=provider,site=site,
                     environment="staging",from_="2026-08-25T10:00:00Z",until="2026-08-25T11:00:00Z",**resource)
        query["from"] = query.pop("from_")
        mapping = dict(id="ship-41",revision="revision-41",artifact_sha256="a"*64,
                       provider=provider,site=site,resource=resource,environment="staging",
                       provider_release="release-41",deployed_at=query["from"],
                       link="https://customer.example/releases/ship-41")
        (self.root/"query.json").write_text(json.dumps(query), encoding="utf-8")
        self.write_mapping([mapping])
        return mapping

    def write_mapping(self, values):
        (self.root/"deployments.json").write_text(json.dumps(dict(schema_version=1,deployments=values)), encoding="utf-8")

    def observe(self, request):
        return reader.observe(self.root,"query.json","deployments.json",self.credentials,request)

    def test_all_adapters_scope_requests_and_retain_only_the_selected_aggregate(self):
        when = reader.epoch("2026-08-25T10:00:00Z")
        cases = [
            ("posthog","us",{"project":41,"event":"installation"},"us.posthog.com",
             {"results":[[0]]},{"count":0}),
            ("sentry","eu",{"organization":"customer","project":41},"de.sentry.io",
             {"data":[{"count()":7}]},{"count":7}),
            ("datadog","us1",{"service":"web","metric":"request.rate"},"api.datadoghq.com",
             {"status":"ok","series":[{"metric":"request.rate","scope":"service:web,env:staging,version:release-41",
                "pointlist":[[when-1000,200],[when,2],[when+1000,4],[when+3600000,500]]}]},{"mean":3.0,"samples":2}),
            ("newrelic","eu",{"account":41,"application":"web"},"api.eu.newrelic.com",
             {"data":{"actor":{"account":{"nrql":{"results":[{"event_count":9}]}}}}},{"count":9}),
        ]
        for provider, site, resource, host, body, value in cases:
            with self.subTest(provider=provider):
                self.setup_query(provider,site,resource)
                def read(url, headers, query=None):
                    parts = urlsplit(url)
                    self.assertEqual(parts.hostname,host)
                    self.assertTrue(all(secret == "fixture-read-key" or secret == "Bearer fixture-read-key"
                                        for secret in headers.values()))
                    statement = json.dumps(query) if query else repr(parse_qs(parts.query))
                    self.assertIn("release-41",statement)
                    self.assertIn("staging",statement)
                    return body
                entry, decision, receipt, notice = self.observe(read)
                self.assertIsNone(notice)
                self.assertNotIn("fixture-read-key",receipt)
                retained = json.loads(receipt)
                self.assertFalse(decision["may_advance"])
                self.assertEqual(retained["observation"]["kind"],"signal")
                self.assertEqual(retained["observation"]["value"],value)
                self.assertEqual(retained["binding"]["candidate"]["artifact_sha256"],"a"*64)
                self.assertEqual(retained["binding"]["scope"]["window_unix_ms"]["end"],when+3600000)
                self.assertEqual(len(retained["artifacts"]),2)
                self.assertEqual(reader.digest(receipt.encode()),decision["stages"][0]["receipt"]["sha256"])

    def test_refresh_preserves_receipt_and_ambiguous_mapping_becomes_unknown(self):
        mapping = self.setup_query("posthog","us",{"project":41,"event":"installation"})
        for count in (2, 4):
            reader.retain(self.root,*self.observe(lambda *args: {"results":[[count]]}))
        self.write_mapping([mapping,{**mapping,"revision":"other"}])
        def unexpected(*args):
            self.fail("An ambiguous deployment cannot query a provider")
        reader.retain(self.root,*self.observe(unexpected))
        (self.root/"deployments.json").unlink()
        reader.retain(self.root,*self.observe(unexpected))
        entry = json.loads((self.root/reader.JOURNAL).read_text())["readings"][0]
        self.assertEqual(entry["notice"],"Release mapping is missing or ambiguous")
        self.assertIsNone(entry["review"]["selected"])
        self.assertEqual(len(entry["review"]["history"]),2)
        self.assertEqual([json.loads(row)["observation"]["value"] for row in entry["review"]["receipts"]],
                         [{"count":2},{"count":4}])

    def test_provider_failure_remains_unknown_without_capturing_error_payload(self):
        self.setup_query("posthog","us",{"project":41,"event":"installation"})
        def failure(*args):
            raise ValueError("private upstream payload that must not become evidence")
        _, decision, raw, _ = self.observe(failure)
        self.assertFalse(decision["may_advance"])
        self.assertEqual(json.loads(raw)["observation"]["kind"],"unknown")
        self.assertNotIn("private upstream payload",raw)


if __name__ == "__main__":
    unittest.main()
</book:copy>

<book:file path="scripts/test-observe-release.py"><book:paste select="#cv-release-provider-tests"/></book:file>

</book:doc>
