# Freesm Horizon 3.1.0.1 · Windows x64

Measured using the opt-in Qt asset benchmark against the previous d7914d8 implementation on the same PC. Three paired rounds per scenario, seconds. Each test uses a disposable data folder. Timers start before parsing the index and stop when the network job completes or all hashes have local files. The cache-only result includes scheduling of the completion callback. No application startup, Java preparation, login, world loading or FPS is included.

| Scenario | Run 1 | Run 2 | Run 3 | Median | Relative to previous |
|---|---:|---:|---:|---:|---:|
| Previous, empty folder, 6 concurrent | 1.805 | 1.655 | 2.278 | 1.805 | 1.00× |
| Current, empty folder, 16 concurrent | 1.383 | 2.242 | 1.421 | 1.421 | 1.27× |
| Current, 10 verified cache hits and 86 requests | 1.280 | 1.311 | 1.150 | 1.280 | 1.41× |
| Current, all 96 copied from verified cache | 0.959 | 0.546 | 0.631 | 0.631 | 2.86× |
| Previous, 5,404 already installed | 2.394 | 0.514 | 0.610 | 0.610 | 1.00× |
| Current, 5,404 already installed | 0.269 | 0.167 | 0.175 | 0.175 | 3.50× |

The first four rows use the same 96 sound effects from index 36, 1,201,439 bytes total. SHA-1 was independently checked for every output against the index. The partial cache used an existing Freesm cache. The full cache used a separate copy of the user's local objects. The last two rows compare planning with an already populated directory. Existing files are checked by name and size as before. Newly imported and downloaded files are checked by hash. No local cache or game files are included in this repository.

Network throughput varies. The second direct download was slower than its baseline. These ratios are specific to the sample and test environment. They do not predict the speedup for large JARs, unrelated hosts, or a full Minecraft install. Existing custom download limits remain in effect.

To run the benchmark build a disposable copy with CMake option FREESM_ASSET_QA=ON. Set QT_QPA_PLATFORM=offscreen and FREESM_ASSET_QA to the path of a local valid asset index. Set FREESM_ASSET_NO_REUSE=1 for cold downloads or FREESM_ASSET_QA_CACHE to a separate read-only object directory for the cache case. Start from an isolated profile with no accounts, an empty objects directory for cold runs, or a populated objects directory for warm runs. Inspect ASSET_QA in the application log. Leave both QA options off in distributable builds.
