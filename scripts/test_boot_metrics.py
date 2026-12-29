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

    def test_no_samples_not_zero_speed(self):
        result = summarize(['unrelated'])
        self.assertEqual(result['ordinary']['samples'], 0)
        self.assertIsNone(result['ordinary']['first_frame_ms'])


if __name__ == '__main__':
    unittest.main()
