#!/usr/bin/env python3
import importlib.util
from pathlib import Path
import tempfile
import shutil
import os
import subprocess
import unittest
from unittest import mock

ROOT=Path(__file__).resolve().parent
def load(name,path):
    spec=importlib.util.spec_from_file_location(name,ROOT/path)
    module=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

profile=load("profile","check-profile.py")
bench=load("bench","benchmark-report.py")
tab5=load("tab5","../../../scripts/tab5.py")

class Profiles(unittest.TestCase):
    def config(self,name):
        config=profile.values(ROOT/"sdkconfig.defaults")
        config.update(profile.values(ROOT/"profiles"/(name+".defaults")))
        config.update({"CONFIG_IDF_TARGET":'"esp32p4"',"CONFIG_SPIRAM":"y",
                       "CONFIG_ESP32P4_SELECTS_REV_LESS_V3":"y","CONFIG_ESP32P4_REV_MIN_1":"y"})
        return config

    def test_all_profiles(self):
        for name in profile.PROFILES:
            actual=self.config(name)
            with self.subTest(name=name):
                self.assertEqual(profile.mismatches(name,actual),[])
                self.assertEqual(sum(actual.get(profile.P+i)=="y" for i in profile.PORTS),1)
                camera=actual.get(profile.P+"CAMERA")=="y"
                for key in ("CONFIG_CAMERA_SC202CS","CONFIG_ESP_VIDEO_ENABLE_ISP_PIPELINE_CONTROLLER"):
                    self.assertEqual(actual.get(key), "y" if camera else "n")
                    broken=actual.copy()
                    broken[key]="n" if camera else "y"
                    self.assertTrue(profile.mismatches(name,broken))
                if camera:
                    for key in ("CONFIG_CAMERA_SC202CS_AUTO_DETECT_MIPI_INTERFACE_SENSOR",
                                "CONFIG_CAMERA_SC202CS_DEFAULT_IPA_JSON_CONFIGURATION_FILE",
                                "CONFIG_CAMERA_SC202CS_MIPI_RAW8_1600X1200_30FPS"):
                        self.assertEqual(actual.get(key),"y")
                        self.assertTrue(profile.mismatches(name,dict(actual,**{key:"n"})))
                for key in ("CONFIG_ESP_HOSTED_AUTO_CALL_INIT_BEFORE_APP_MAIN",
                            "CONFIG_ESP_HOSTED_HOST_TRANSPORT_RESTART_ON_FAILURE"):
                    self.assertTrue(profile.mismatches(name,dict(actual,**{key:"y"})))
                self.assertTrue(profile.mismatches(name,dict(actual,CONFIG_ESP_HOSTED_HOST_CP_BRINGUP_ON_TIMEOUT_NONE="n")))
                self.assertTrue(profile.mismatches(name,dict(actual,CONFIG_FATFS_LFN_HEAP="n")))
                self.assertTrue(profile.mismatches(name,dict(actual,CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY="n")))
                for port in profile.PORTS:
                    actual2=actual.copy()
                    sym=profile.P+port
                    actual2[sym]="n" if actual2.get(sym)=="y" else "y"
                    self.assertTrue(profile.mismatches(name,actual2))
                self.assertTrue(profile.mismatches(name,dict(actual,CONFIG_BSP_SD_FORMAT_ON_MOUNT_FAIL="y")))
                self.assertTrue(profile.mismatches(name,dict(actual,CONFIG_BSP_LCD_USE_DMA2D="y")))
                self.assertTrue(profile.mismatches(name,dict(actual,CONFIG_BSP_LCD_DPI_BUFFER_NUMS="1")))
                self.assertTrue(profile.mismatches(name,dict(actual,CONFIG_FREERTOS_HZ="100")))
                self.assertTrue(profile.mismatches(name,dict(actual,CONFIG_IDF_TARGET='"esp32s3"')))
                self.assertTrue(profile.mismatches(name,dict(actual,CONFIG_ESP32P4_SELECTS_REV_LESS_V3="n")))

    def test_offline_profile_keeps_local_hardware(self):
        original=self.config("camera-ppa")
        offline=self.config("camera-ppa-offline")
        self.assertEqual(original[profile.P+"WIFI"],"y")
        self.assertEqual(offline[profile.P+"WIFI"],"n")
        self.assertEqual({k:v for k,v in original.items() if k != profile.P+"WIFI"},
                         {k:v for k,v in offline.items() if k != profile.P+"WIFI"})
        self.assertTrue(profile.mismatches("camera-ppa-offline",original))

    def test_single_public_platformio_target(self):
        import configparser
        config=configparser.ConfigParser(interpolation=None)
        config.read(ROOT.parents[2]/"platformio.ini")
        self.assertEqual([s for s in config.sections() if s.startswith("env:tab5")],["env:tab5"])
        tab5=config["env:tab5"]
        self.assertEqual(tab5["framework"],"espidf")
        self.assertEqual(tab5["board_build.cmake_extra_args"],"-DPOCKETOS_TAB5_PROFILE=camera-ppa-offline")

    def test_migrate_generated_scanout_config_without_touching_other_values(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            tab5.migrate_scanout_config(root)
            path=root/"sdkconfig.tab5"
            path.write_bytes(b"CONFIG_BSP_LCD_DPI_BUFFER_NUMS=1\r\nCONFIG_FREERTOS_HZ=100\nCONFIG_OTHER=y\n")
            tab5.migrate_scanout_config(root)
            expected=b"CONFIG_BSP_LCD_DPI_BUFFER_NUMS=2\r\nCONFIG_FREERTOS_HZ=1000\nCONFIG_OTHER=y\n"
            self.assertEqual(path.read_bytes(),expected)
            tab5.migrate_scanout_config(root)
            self.assertEqual(path.read_bytes(),expected)

    def test_kconfig_comments(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"sdkconfig"
            p.write_text("CONFIG_TEST=y\n# CONFIG_OTHER is not set\n# normal comment\n")
            self.assertEqual(profile.values(p),{"CONFIG_TEST":"y","CONFIG_OTHER":"n"})

class FlashProfile(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)
        for f in ("build.sh","check-profile.py"):
            shutil.copy(ROOT/f,self.root/f)
        shutil.copytree(ROOT/"profiles",self.root/"profiles")
        self.profile="camera-ppa"
        self.build=self.root/("build-rc4-"+self.profile)
        for f in ("pocketos_tab5_native.bin","flasher_args.json",
                  "bootloader/bootloader.bin","partition_table/partition-table.bin"):
            p=self.build/f
            p.parent.mkdir(parents=True,exist_ok=True)
            p.write_text("test fixture only")
        self.config=self.build/"sdkconfig"
        self.config.write_text((ROOT/"sdkconfig.defaults").read_text()+"\n"+(ROOT/"profiles"/(self.profile+".defaults")).read_text()
                               +'\nCONFIG_IDF_TARGET="esp32p4"\nCONFIG_SPIRAM=y\nCONFIG_ESP32P4_SELECTS_REV_LESS_V3=y\nCONFIG_ESP32P4_REV_MIN_1=y\n')
        self.called=self.root/"called"
        stub=self.root/"idf.py"
        stub.write_text('#!/bin/sh\nif [ "$1" = "--version" ]; then echo "$TEST_IDF"; else printf "%s\\n" "$@" > "$TEST_CALLED"; fi\n')
        stub.chmod(0o755)
        self.env=dict(os.environ,PATH=str(self.root)+os.pathsep+os.environ["PATH"],
                      TEST_IDF="ESP-IDF v5.5.2",TEST_CALLED=str(self.called))

    def run_wrapper(self,*args,ok):
        self.called.unlink(missing_ok=True)
        result=subprocess.run(["sh",str(self.root/"build.sh"),*args],
                              env=self.env,capture_output=True,text=True)
        self.assertEqual(result.returncode==0,ok,result.stdout+result.stderr)
        self.assertEqual(self.called.exists(),ok)
        return self.called.read_text().splitlines() if ok else []

    def test_flash_and_monitor_keep_profile_and_port(self):
        for action in ("flash","monitor"):
            self.assertEqual(self.run_wrapper(action+"-profile",self.profile,"/dev/ttyTEST",ok=True),
                ["-B",self.build.name,"-D","SDKCONFIG="+str(self.config),"-p","/dev/ttyTEST",action])

    def test_rejects_missing_or_mismatched_firmware(self):
        self.run_wrapper("flash-profile",self.profile,ok=False)
        self.run_wrapper("flash-profile","unknown","/dev/ttyTEST",ok=False)
        self.run_wrapper("flash-profile","default","/dev/ttyTEST",ok=False)
        self.env["TEST_IDF"]="ESP-IDF v5.5.3"
        self.run_wrapper("flash-profile",self.profile,"/dev/ttyTEST",ok=False)
        self.env["TEST_IDF"]="ESP-IDF v5.5.2"
        original=self.config.read_text()
        self.config.write_text(original.replace("CONFIG_SPIRAM=y","CONFIG_SPIRAM=n"))
        self.run_wrapper("flash-profile",self.profile,"/dev/ttyTEST",ok=False)
        self.config.write_text(original)
        (self.build/"bootloader/bootloader.bin").unlink()
        self.run_wrapper("flash-profile",self.profile,"/dev/ttyTEST",ok=False)

class PinnedPlatformIO(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(prefix="tab5 toolchain ")
        self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)
        self.env=tab5.build_environment(self.root, {"PATH":"/usr/bin"})

    def test_isolated_directories_and_pin(self):
        original={"PATH":"/usr/bin", "PLATFORMIO_CORE_DIR":"/old/core",
                  "PLATFORMIO_PACKAGES_DIR":"/old/packages",
                  "PLATFORMIO_PLATFORMS_DIR":"/old/platforms",
                  "PLATFORMIO_CACHE_DIR":"/old/cache",
                  "PLATFORMIO_GLOBALLIB_DIR":"/old/lib",
                  "PLATFORMIO_WORKSPACE_DIR":"/old/workspace",
                  "PLATFORMIO_BUILD_DIR":"/old/build",
                  "PLATFORMIO_BUILD_CACHE_DIR":"/old/build-cache",
                  "PLATFORMIO_LIBDEPS_DIR":"/old/deps",
                  "PYTHONPATH":"/old/python", "PYTHONHOME":"/old/python",
                  "PLATFORMIO_UPLOAD_PORT":"/dev/ttyTEST"}
        env=tab5.build_environment(self.root, original)
        private=self.root/".pio/tab5-core-6.1.18"
        self.assertEqual(env["PLATFORMIO_CORE_DIR"], str(private/"core"))
        self.assertEqual(env["PLATFORMIO_BUILD_DIR"], str(private/"workspace/build"))
        self.assertEqual(env["PLATFORMIO_LIBDEPS_DIR"], str(private/"workspace/libdeps"))
        self.assertEqual(env["VIRTUAL_ENV"], str(private/"venv"))
        self.assertEqual(env["PLATFORMIO_UPLOAD_PORT"],"/dev/ttyTEST")
        for key in ("PLATFORMIO_PACKAGES_DIR","PLATFORMIO_PLATFORMS_DIR","PLATFORMIO_CACHE_DIR",
                    "PLATFORMIO_GLOBALLIB_DIR","PLATFORMIO_BUILD_CACHE_DIR","PYTHONPATH","PYTHONHOME"):
            self.assertNotIn(key,env)
        self.assertEqual(original["PLATFORMIO_CORE_DIR"],"/old/core")

    def test_exact_core_reused_without_install(self):
        python=tab5.python_in(self.root/tab5.TOOLCHAIN/"venv")
        python.parent.mkdir(parents=True)
        python.touch()
        with mock.patch.object(tab5,"installed_version",return_value=tab5.CORE_VERSION), \
             mock.patch.object(tab5.subprocess,"run") as process:
            self.assertEqual(tab5.ensure_core(self.root,self.env),python)
            process.assert_not_called()

    def test_bootstrap_or_repair_version_then_verify(self):
        python=tab5.python_in(self.root/tab5.TOOLCHAIN/"venv")
        with mock.patch.object(tab5,"installed_version",side_effect=[None,tab5.CORE_VERSION]), \
             mock.patch.object(tab5.subprocess,"run") as process:
            self.assertEqual(tab5.ensure_core(self.root,self.env),python)
            commands=[call.args[0] for call in process.call_args_list]
            self.assertEqual(commands[0][1:3],["-m","venv"])
            self.assertEqual(commands[1], [str(python),"-m","pip","install","--force-reinstall",
                                           "platformio==6.1.18"])
        python.parent.mkdir(parents=True)
        python.touch()
        with mock.patch.object(tab5,"installed_version",return_value="6.2.0"), \
             mock.patch.object(tab5.subprocess,"run") as process:
            with self.assertRaises(RuntimeError):
                tab5.ensure_core(self.root,self.env)
            self.assertEqual(process.call_count,1)

    def test_flash_and_monitor_stop_on_upload_failure(self):
        python=tab5.python_in(self.root/tab5.TOOLCHAIN/"venv")
        with mock.patch.object(tab5,"ensure_core",return_value=python), \
             mock.patch.object(tab5.subprocess,"run") as process:
            tab5.run("flash","/dev/ttyTEST",self.root)
            self.assertEqual([call.args[0] for call in process.call_args_list],[
                [str(python),"-m","platformio","run","-e","tab5","-t","upload",
                 "--upload-port","/dev/ttyTEST"],
                [str(python),"-m","platformio","device","monitor","-e","tab5",
                 "--port","/dev/ttyTEST"]])
            for call in process.call_args_list:
                self.assertEqual(call.kwargs["cwd"],self.root)
                self.assertTrue(call.kwargs["check"])
            process.reset_mock(side_effect=True)
            process.side_effect=subprocess.CalledProcessError(1, ["upload"])
            with self.assertRaises(subprocess.CalledProcessError):
                tab5.run("flash",root=self.root)
            self.assertEqual(process.call_count,1)

    def test_only_tab5_target_and_explicit_actions(self):
        self.assertEqual(tab5.pio_commands("build"),[["run","-e","tab5"]])
        self.assertEqual(tab5.pio_commands("clean"),[["run","-e","tab5","-t","clean"]])
        self.assertEqual(tab5.pio_commands("upload"),[["run","-e","tab5","-t","upload"]])
        self.assertEqual(tab5.pio_commands("monitor"),[["device","monitor","-e","tab5"]])
        with self.assertRaises(SystemExit):
            tab5.main(["build","--port","/dev/ttyTEST"])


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
