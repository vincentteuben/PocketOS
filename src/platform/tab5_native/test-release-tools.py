#!/usr/bin/env python3
import importlib.util
from pathlib import Path
import tempfile
import unittest

ROOT=Path(__file__).resolve().parent
def load(name,path):
    spec=importlib.util.spec_from_file_location(name,ROOT/path)
    module=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

profile=load("profile","check-profile.py")
bench=load("bench","benchmark-report.py")

class Profiles(unittest.TestCase):
    def config(self,name):
        config=profile.values(ROOT/"profiles"/(name+".defaults"))
        config.update({"CONFIG_IDF_TARGET":'"esp32p4"',"CONFIG_SPIRAM":"y"})
        return config

    def test_all_profiles(self):
        for name in profile.PROFILES:
            actual=self.config(name)
            with self.subTest(name=name):
                self.assertEqual(profile.mismatches(name,actual),[])
                self.assertEqual(sum(actual.get(profile.P+i)=="y" for i in profile.PORTS),1)
                for port in profile.PORTS:
                    actual2=actual.copy()
                    sym=profile.P+port
                    actual2[sym]="n" if actual2.get(sym)=="y" else "y"
                    self.assertTrue(profile.mismatches(name,actual2))
                self.assertTrue(profile.mismatches(name,dict(actual,CONFIG_BSP_SD_FORMAT_ON_MOUNT_FAIL="y")))
                self.assertTrue(profile.mismatches(name,dict(actual,CONFIG_BSP_LCD_USE_DMA2D="y")))
                self.assertTrue(profile.mismatches(name,dict(actual,CONFIG_IDF_TARGET='"esp32s3"')))

    def test_kconfig_comments(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"sdkconfig"
            p.write_text("CONFIG_TEST=y\n# CONFIG_OTHER is not set\n# normal comment\n")
            self.assertEqual(profile.values(p),{"CONFIG_TEST":"y","CONFIG_OTHER":"n"})

class Benchmark(unittest.TestCase):
    def capture(self):
        return ("ROTATE_BENCH r=90 cpu_us=3000 ppa_us=1000\n"
          "ROTATE_BENCH r=180 cpu_us=4000 ppa_us=1000\n"
          "ROTATE_BENCH r=270 cpu_us=5000 ppa_us=1000\n"
          "PPA_FILL_BENCH cpu_us=10 ppa_us=2 verified=1\n"
          "PPA_BLIT_BENCH cpu_us=100 ppa_us=20 verified=1\n"+bench.BOOT+"\n"
          "PRESENT count full=90 partial=30 ppa=70 avg_full_us=5000 avg_partial_us=100")

    def test_complete(self):
        r=bench.parse(self.capture())
        self.assertTrue(r["ppa_complete"])
        self.assertEqual(r["timings"]["rotate-270"]["speedup"],5)
        self.assertEqual(r["present"]["ppa"],70)

    def test_failure(self):
        for log in ["HOST ONLY",self.capture()+"\nHOST ONLY", self.capture()+"\n"+bench.BOOT]:
            with self.assertRaises(ValueError):
                bench.parse(log)
        self.assertFalse(bench.parse(self.capture().replace("verified=1","verified=0"))["ppa_complete"])
        self.assertFalse(bench.parse(self.capture()+"\nPPA benchmark failed")["ppa_complete"])
        self.assertFalse(bench.parse(self.capture().replace("ppa_us=1000","ppa_us=0"))["ppa_complete"])
        with self.assertRaises(ValueError):
            bench.parse(self.capture().replace("ppa=70","ppa=100"))

if __name__=="__main__":
    unittest.main(verbosity=2)
