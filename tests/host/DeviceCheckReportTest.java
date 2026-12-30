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
            String rejected = "device-check +1ms trustd pid=1 secret 0\n"
                    + "device-check " + ok + " Cookie=PRIVATE\n"
                    + "log: device-check " + ok + "\n";
            Files.write(file, (rejected + "device-check " + ok + "\ndevice-check " + ok)
                    .getBytes(StandardCharsets.US_ASCII));
            if (!DeviceCheckReport.read(home.toFile()).equals(ok)) throw new AssertionError();
            if (args.length > 0) {
                Files.copy(java.nio.file.Paths.get(args[0]), file, java.nio.file.StandardCopyOption.REPLACE_EXISTING);
                String events = DeviceCheckReport.read(home.toFile());
                if (events.contains("PRIVATE") || !events.contains("NSURLErrorDomain -1001")
                        || !events.endsWith("ChatGPT pid=838 exec 0")) throw new AssertionError();
            }
        } finally {
            Files.deleteIfExists(file);
            Files.delete(home);
        }
    }
}
