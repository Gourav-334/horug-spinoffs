import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import runner
from oracle import check_subset


class HarnessTests(unittest.TestCase):
    def test_catalog_defines_six_categories_and_all_six_operations(self):
        catalog = runner.read_json(runner.CATALOG)
        self.assertEqual(len(catalog["categories"]), 6)
        self.assertEqual(len(catalog["operations"]), 6)
        for category in catalog["categories"]:
            self.assertEqual(set(category["variants"]),
                             {operation["id"] for operation in catalog["operations"]})

    def test_all_json_assets_parse(self):
        sample = Path(__file__).resolve().parents[1]
        paths = list(sample.glob("*.json")) + list((sample / "oracles").glob("*.json"))
        self.assertGreaterEqual(len(paths), 8)
        for path in paths:
            with path.open(encoding="utf-8") as stream:
                json.load(stream)

    def test_oracle_subset_and_contains_semantics(self):
        actual = {"entities": [{"type": "DATE", "value": "2026-12-31"},
                               {"type": "TIME", "value": "10:30:00"}]}
        expected = {"entities": {"$contains": [{"type": "TIME"}]}}
        self.assertEqual(check_subset(actual, expected), [])
        self.assertTrue(check_subset(actual, {"entities": {"$contains": [{"type": "IPV4"}]}}))

    def test_experiment_config_requires_controls_and_repeated_trials(self):
        config = {"model": {"provider": "p", "name": "m", "version_or_snapshot": "v"},
                  "reasoning_budget": "fixed", "tool_permissions": "fixed",
                  "execution_environment": {"os": "Ubuntu", "release": "24.04"},
                  "task_spec_hash": "sha256:a", "acceptance_oracle_hash": "sha256:b",
                  "starting_fixture_pair_id": "pair-01", "documentation_access": {"horug": True},
                  "trial_count_planned": 3}
        runner.validate_config(config)
        config["trial_count_planned"] = 1
        with self.assertRaises(SystemExit):
            runner.validate_config(config)

    def test_report_excludes_failed_pairs_and_missing_telemetry(self):
        records = [{"tracks": {
            "conventional": {"acceptance": {"status": "passed"},
                             "telemetry": {"input_tokens": 100}},
            "horug": {"acceptance": {"status": "passed"},
                      "telemetry": {"input_tokens": 80}}}},
                   {"tracks": {
            "conventional": {"acceptance": {"status": "failed"},
                             "telemetry": {"input_tokens": 10}},
            "horug": {"acceptance": {"status": "passed"},
                      "telemetry": {"input_tokens": 5}}}}]
        result = runner.summarize(records)
        self.assertEqual(result["metrics"]["input_tokens"]["available_pairs"], 1)
        self.assertEqual(result["metrics"]["input_tokens"]["mean_relative_reduction_percent"], 20.0)
        self.assertEqual(result["acceptance_pass_rate"], 0.75)
        self.assertIsNone(result["metrics"]["api_cost"]["mean_horug"])


if __name__ == "__main__":
    unittest.main()
