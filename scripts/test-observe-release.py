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
