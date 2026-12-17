// SPDX-License-Identifier: GPL-3.0-or-later
package org.csweb.loader;

import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;

/**
 * Collects garbage when memory outside the Java heap grows.
 *
 * Some Java objects own native memory that only a collection frees: each java.util.regex.Matcher holds a
 * copy of the text it searches, and Kotlin's Regex.findAll makes a Matcher per match, so going through
 * a playlist of 1.3 MB with 5,663 entries copies it 5,663 times. On Android ART asks malloc how much is in
 * use and collects in time. This ART runs on musl, which has no such question to answer: it counts the
 * few hundred bytes the objects themselves declare, and the process grew to gigabytes and was killed.
 * This thread asks the kernel instead.
 */
final class NativeMemory implements Runnable {
    private static final int PAGE_KB = 4;
    private static final int GROWTH_KB = 32 << 10;       // since the last collection, before another one
    private static final int IDLE_MS = 50, GROWING_MS = 5;

    private final byte[] line = new byte[128];

    static void watch() {
        Thread t = new Thread(new NativeMemory(), "csweb-native-memory");
        t.setDaemon(true);
        t.setPriority(Thread.MAX_PRIORITY);
        t.start();
    }

    @Override public void run() {
        try (RandomAccessFile statm = new RandomAccessFile("/proc/self/statm", "r")) {
            long floor = outsideHeapKb(statm), last = floor;
            while (true) {
                long now = outsideHeapKb(statm);
                floor = Math.min(floor, now);
                if (now - floor > GROWTH_KB) {
                    long start = System.nanoTime();
                    Runtime.getRuntime().gc();  // System.gc() may skip it
                    long tookMs = (System.nanoTime() - start) / 1_000_000;
                    Thread.sleep(Math.max(GROWING_MS, tookMs));  // the memory is freed by another thread; never more than half the time
                    floor = now = outsideHeapKb(statm);  // what is left is in use
                } else {
                    Thread.sleep(now - last > (1 << 10) ? GROWING_MS : IDLE_MS);
                }
                last = now;
            }
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        } catch (Exception e) {
            System.err.println("csweb: native memory is not watched: " + e);
        }
    }

    /** Resident memory that is neither a file's nor the Java heap's. */
    private long outsideHeapKb(RandomAccessFile statm) throws Exception {
        statm.seek(0);
        int n = statm.read(line);
        return residentKb(new String(line, 0, Math.max(n, 0), StandardCharsets.US_ASCII)) - (Runtime.getRuntime().totalMemory() >> 10);
    }

    /** From a line of /proc/self/statm: size, resident, shared... in pages. */
    static long residentKb(String statm) {
        String[] f = statm.trim().split(" ");
        return (Long.parseLong(f[1]) - Long.parseLong(f[2])) * PAGE_KB;
    }
}
