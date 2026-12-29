# Settings verification

Run the [native suites](../native-tests.md) and exercise the [mobile features](README.md)
with synthetic accounts and records. Inspect the generated screens on a host
before checking physical input.

| Area | What to check on hardware |
| --- | --- |
| Home | Scroll past the first six items, select with Enter and return with Back. |
| Time | Compare manual and network time across a date boundary. Disconnect the network and confirm the clock continues. |
| Settings | Visit every page by touch and keyboard. Verify focus, saved switches and recovery after restart. |
| Power | On battery, try sleep with and without cellular coverage. Check typing after waking with Enter then Space on supported profiles. |
| Display | Watch for missed input or stale rows during refresh and when opening the shade. |

Use a test device and obtain permission before changing stored values,
connecting a network or making calls. Keep personal records and device
identifiers out of reports.
