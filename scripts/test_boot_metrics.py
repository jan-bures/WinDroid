import unittest
from boot_metrics import summarize


class BootMetrics(unittest.TestCase):
    def test_setup_separate_from_ordinary_boots(self):
        result = summarize([
            'I W10M.performance: first_frame_ms=1000 prepare_ms=200 kernel_ms=800 setup=false',
            'I W10M.performance: first_frame_ms=1200 prepare_ms=300 kernel_ms=900 setup=false',
            'I W10M.performance: first_frame_ms=90000 prepare_ms=10000 kernel_ms=80000 setup=true',
            'I W10M.performance: first_frame_ms=4 prepare_ms=4 kernel_ms=4 setup=false',
            'I other: first_frame_ms=999 prepare_ms=0 kernel_ms=999 setup=false',
        ])
        self.assertEqual(result['ordinary']['samples'], 2)
        self.assertEqual(result['ordinary']['first_frame_ms']['median'], 1100)
        self.assertEqual(result['setup']['samples'], 1)

    def test_transitions_are_not_boot_samples(self):
        report = summarize([
            "04-01 23:59:59.900 12 12 I W10M    : Unpacking(work=COPY, done=null)",
            "04-02 00:00:00.123 12 12 I W10M    : Limited",
            "04-02 00:00:09.000 12 12 I W10M    : Starting",
            "04-02 00:00:10.050 12 12 I W10M    : Unpacking(work=UNPACK, done=0.0)",
            "04-02 00:00:15.100 12 12 I W10M    : Starting",
            "04-02 00:00:16.100 13 13 I W10M    : Unpacking(work=UNPACK, done=0.0)",
            "04-02 00:00:17.100 13 13 I W10M    : Failed(reason)",
            "04-02 00:00:18.100 13 13 I W10M    : Starting",
            "04-02 00:00:17.100 13 13 I W10M    : Unpacking(work=UNPACK, done=0.0)",
        ])
        phases = report["android_transitions"]
        for key, ms in zip(("copy_exit_ms", "start_to_unpack_ms", "unpack_to_start_ms"),
                           (223, 1050, 5050)):
            self.assertEqual(phases[key], {"samples": 1, "median": ms})
        self.assertEqual(report["setup"]["samples"] + report["ordinary"]["samples"], 0)

    def test_no_samples_not_zero_speed(self):
        result = summarize(['unrelated'])
        self.assertEqual(result['ordinary']['samples'], 0)
        self.assertIsNone(result['ordinary']['first_frame_ms'])


if __name__ == '__main__':
    unittest.main()
