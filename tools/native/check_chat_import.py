"""Offline tests for the USB helper. No serial devices or credentials."""
from contextlib import redirect_stderr, redirect_stdout
import errno
from io import StringIO
from pathlib import Path
import sys
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import import_chat_key as helper
from import_chat_key import provision


class CommandTests(unittest.TestCase):
    def setUp(self):
        self.phone = Mock(vid=0x303A, pid=0x1001, product="Jstn OS Gadget", device="phone")
        self.devices = self.start_patch(helper.list_ports, "comports", return_value=[self.phone])
        self.open_port = self.start_patch(helper.serial, "Serial")
        self.port = self.open_port.return_value.__enter__.return_value
        self.port.write.side_effect = len
        self.key = "AQ." + "x" * 40
        self.prompt = self.start_patch(helper.getpass, "getpass", return_value=self.key)
        self.start_patch(sys, "stdin", isatty=Mock(return_value=True))
        self.output = StringIO()

    def start_patch(self, target, attribute, **kwargs):
        change = patch.object(target, attribute, **kwargs)
        self.addCleanup(change.stop)
        return change.start()

    def command(self, *args):
        with patch.object(sys, "argv", ["import_chat_key.py", "--provider", "gemini", *args]), \
                redirect_stdout(self.output), redirect_stderr(self.output):
            helper.main()

    def fails_before_prompt(self, message, *args):
        with self.assertRaises(SystemExit) as error:
            self.command(*args)
        self.assertEqual(error.exception.code, 1)
        self.assertIn(message, self.output.getvalue())
        self.prompt.assert_not_called()
        self.port.write.assert_not_called()

    def test_detect_phone_and_recheck_ready_after_hidden_prompt(self):
        self.devices.return_value.append(Mock(vid=0x303A, pid=0x1001, product="Bootloader"))
        self.port.read_until.side_effect = [b"ATLAS-GEM1 READY\n", b"ATLAS-GEM1 READY\n", b"ATLAS-GEM1 OK\n"]
        self.command()
        self.assertEqual(self.open_port.call_args.args[0], "phone")
        self.prompt.assert_called_once()
        self.assertEqual(self.port.reset_input_buffer.call_count, 2)
        self.port.write.assert_called_once_with(b"ATLAS-GEM1 " + self.key.encode() + b"\n")
        self.assertIn("confirmed", self.output.getvalue())
        self.assertNotIn(self.key, self.output.getvalue())

    def test_legacy_usb_name_and_mixed_devices(self):
        legacy = Mock(vid=0x303A, pid=0x1001, product="AtlasOS Gadget", device="legacy")
        self.devices.return_value = [legacy]
        self.assertEqual(helper.detect_phone(), "legacy")
        self.devices.return_value.append(self.phone)
        self.fails_before_prompt("Multiple Jstn OS phones")

    def test_no_guessing_device(self):
        self.devices.return_value = [Mock(vid=0x303A, pid=0x1001, product="Bootloader"),
                                     Mock(vid=1, pid=2, product="Jstn OS Gadget")]
        self.fails_before_prompt("No Jstn OS phone")
        self.devices.return_value = [self.phone, self.phone]
        self.fails_before_prompt("Multiple Jstn OS phones")
        self.open_port.assert_not_called()

    def test_bad_explicit_port(self):
        for code, message in [(errno.ENOENT, "does not exist"), (errno.EBUSY, "Close any serial monitor")]:
            self.open_port.side_effect = helper.serial.SerialException(code, "open failed")
            self.fails_before_prompt(message, "missing")
        self.devices.assert_not_called()

    def test_wrong_provider_before_prompt(self):
        self.port.read_until.return_value = b"ATLAS-KEY1 READY\n"
        self.fails_before_prompt("Provider mismatch")

    def test_expired_during_prompt(self):
        self.port.read_until.return_value = b"ATLAS-GEM1 READY\n"
        with patch.object(helper.time, "monotonic", side_effect=[0, 1, 30, 41]), self.assertRaises(SystemExit):
            self.command()
        self.prompt.assert_called_once()
        self.port.write.assert_not_called()
        self.assertIn("Phone not ready", self.output.getvalue())
        self.assertNotIn(self.key, self.output.getvalue())


class ImportTests(unittest.TestCase):
    def setUp(self):
        self.port = Mock()
        self.port.write.side_effect = len
        self.key = "sk-" + "x" * 50

    def test_wait_for_phone_and_confirm_once(self):
        self.port.read_until.side_effect = [
            b"boot\n", b"ATLAS-KEY1 READY\r\n", b"noise\n", b"ATLAS-KEY1 OK\r\n"
        ]
        provision(self.port, self.key)
        self.port.reset_input_buffer.assert_called_once()
        self.port.write.assert_called_once_with(b"ATLAS-KEY1 " + self.key.encode() + b"\n")
        self.port.flush.assert_called_once()

    def test_maximum_key_frame(self):
        self.port.read_until.side_effect = [b"ATLAS-KEY1 READY\n", b"ATLAS-KEY1 OK\n"]
        provision(self.port, "sk-" + "x" * 253)
        self.assertEqual(len(self.port.write.call_args.args[0]), 268)

    def test_invalid_input(self):
        for value in ["bad", self.key + "\n", "sk-" + "a"*254]:
            with self.assertRaises(ValueError):
                provision(self.port, value)
        self.port.write.assert_not_called()

    def test_gemini_auth_and_standard_keys(self):
        for key in ["AQ." + "a" * 253, "AIza" + "x" * 35]:
            self.port.read_until.side_effect = [b"ATLAS-GEM1 READY\r\n", b"ATLAS-GEM1 OK\r\n"]
            provision(self.port, key, "gemini")
            self.port.write.assert_called_once_with(b"ATLAS-GEM1 " + key.encode() + b"\n")
            self.port.write.reset_mock()

    def test_reject_wrong_provider_before_sending(self):
        google = "AQ." + "x" * 40
        for provider, key in [("openai", google), ("gemini", self.key),
                              ("gemini", google + "\r"), ("gemini", google + "x" * 214)]:
            with self.assertRaises(ValueError):
                provision(self.port, key, provider)
        self.port.read_until.return_value = b"ATLAS-KEY1 READY\n"
        with self.assertRaisesRegex(RuntimeError, "mismatch"):
            provision(self.port, google, "gemini")
        self.port.read_until.return_value = b"ATLAS-GEM1 READY\n"
        with self.assertRaisesRegex(RuntimeError, "mismatch"):
            provision(self.port, self.key)
        self.port.write.assert_not_called()

    def test_gemini_rejected_once(self):
        self.port.read_until.side_effect = [b"ATLAS-GEM1 READY\n", b"ATLAS-GEM1 ERROR\n"]
        with self.assertRaisesRegex(RuntimeError, "rejected"):
            provision(self.port, "AQ." + "x" * 35, "gemini")
        self.port.write.assert_called_once()

    def test_no_retry_after_error(self):
        self.port.read_until.side_effect = [b"ATLAS-KEY1 READY\n", b"ATLAS-KEY1 ERROR\n"]
        with self.assertRaises(RuntimeError):
            provision(self.port, self.key)
        self.port.write.assert_called_once()

    def test_no_retry_after_short_write(self):
        self.port.read_until.return_value = b"ATLAS-KEY1 READY\n"
        self.port.write.side_effect = lambda data: len(data)-1
        with self.assertRaises(RuntimeError):
            provision(self.port, self.key)
        self.port.write.assert_called_once()


if __name__ == "__main__":
    unittest.main()
