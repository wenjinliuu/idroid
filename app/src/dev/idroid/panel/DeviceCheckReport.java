// SPDX-License-Identifier: GPL-3.0-or-later
package dev.idroid.panel;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.util.ArrayDeque;
import java.util.regex.Pattern;

/** Deliberately separate from sharing the full log archive. Never include raw guest text. */
final class DeviceCheckReport {
    static final String NEXT_BOOT = "mac_device_check_next_boot";
    private static final String PREFIX = "device-check ";
    private static final Pattern EVENT = Pattern.compile(
            "\\+[0-9]{1,13}ms (launchd|ChatGPT|devicecheckd|mobileactivationd|securityd|trustd)"
            + " pid=[0-9]{1,10} (enabled|exec|exit|jetsam|busy|idle|stderr|limit|timeout|ucrt"
            + "|certificate-failed|device-check|com\\.apple\\.MobileActivation\\.ErrorDomain"
            + "|DCErrorDomain|NSURLErrorDomain|NSPOSIXErrorDomain|NSOSStatusErrorDomain"
            + "|NSCocoaErrorDomain|kCFErrorDomainCFNetwork) -?[0-9]{1,10}");

    private DeviceCheckReport() {}

    static String read(File home) throws IOException {
        File file = new File(home, "ikernel.log");
        if (!file.isFile()) return "";
        try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
            long end = in.length();
            int size = (int) Math.min(end, 2L << 20);
            byte[] buf = new byte[size];
            in.seek(end - size);
            in.readFully(buf);
            String text = new String(buf, StandardCharsets.US_ASCII);
            ArrayDeque<String> events = new ArrayDeque<>();
            int start = size == end ? 0 : text.indexOf('\n') + 1;
            while (start < size) {
                int next = text.indexOf('\n', start);
                if (next < 0) break; // may be reading during a write
                if (next - start <= 160 && text.startsWith(PREFIX, start)) {
                    String event = text.substring(start + PREFIX.length(), next);
                    if (EVENT.matcher(event).matches()) {
                        if (events.size() >= 160) events.removeFirst();
                        events.addLast(event);
                    }
                }
                start = next + 1;
            }
            return String.join("\n", events);
        }
    }
}
