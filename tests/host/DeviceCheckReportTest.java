// SPDX-License-Identifier: GPL-3.0-or-later
package dev.idroid.panel;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;

public final class DeviceCheckReportTest {
    public static void main(String[] args) throws Exception {
        Path home = Files.createTempDirectory("device-check-test");
        Path file = home.resolve("ikernel.log");
        try {
            if (!DeviceCheckReport.read(home.toFile()).isEmpty()) throw new AssertionError();
            String ok = "+320ms devicecheckd pid=837 NSURLErrorDomain -1001";
            String rejected = "device-check +2ms devicecheckd pid=1 dc-mention 431\n"
                    + "device-check +3ms devicecheckd pid=1 comXappleXdevicecheckXerror 3\n"
                    + "device-check +1ms trustd pid=1 secret 0\n"
                    + "device-check " + ok + " Cookie=PRIVATE\n"
                    + "log: device-check " + ok + "\n";
            Files.write(file, (rejected + "device-check " + ok + "\ndevice-check " + ok)
                    .getBytes(StandardCharsets.US_ASCII));
            if (!DeviceCheckReport.read(home.toFile()).equals(ok)) throw new AssertionError();
            if (args.length > 0) {
                Files.copy(java.nio.file.Paths.get(args[0]), file, java.nio.file.StandardCopyOption.REPLACE_EXISTING);
                String events = DeviceCheckReport.read(home.toFile());
                if (events.contains("PRIVATE") || !events.contains("NSURLErrorDomain -1001")
                        || !events.contains("devicecheckd pid=839 aks-ref-unsupported\n")
                        || !events.contains("devicecheckd pid=839 dc-mention\n")
                        || !events.contains("com.apple.devicecheck.error 0\n")
                        || !events.contains("NSURLErrorDomain -1009\n")
                        || !events.contains("ucrt-unavailable\n")
                        || !events.endsWith("ChatGPT pid=838 exec")) throw new AssertionError();
            }
        } finally {
            Files.deleteIfExists(file);
            Files.delete(home);
        }
    }
}
