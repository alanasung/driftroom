package driftroom.runner;

import driftroom.Flyer;
import driftroom.FlyerProgram;
import driftroom.Link;
import java.io.BufferedReader;
import java.io.ByteArrayInputStream;
import java.io.FileDescriptor;
import java.io.FileOutputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.io.PrintStream;
import java.lang.management.ManagementFactory;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Modifier;
import java.nio.charset.StandardCharsets;
import java.nio.file.Path;

/**
 * Runs one student program in its own process, under the referee in host/.
 *
 * <p>Lines in: {@code S point hex*20}. Lines out: {@code R} when ready, {@code C hex*6} per tick,
 * {@code W code} for a warning, or {@code E code TAB file TAB line TAB detail} and exit. Numbers
 * travel as the 16 hex digits of their IEEE-754 bits so that nothing is rounded.
 */
public final class Main {
    private static final long CPU_LIMIT_NS = 1_000_000_000L;
    private static final long WALL_LIMIT_NS = 10_000_000_000L;

    private static PrintStream toHost;
    private static Gate gate;
    private static FlyerProgram program;
    private static volatile long busySince; /* 0 when no student code is running */

    public static void main(String[] args) throws Exception {
        toHost = new PrintStream(new FileOutputStream(FileDescriptor.out), false, "US-ASCII");
        PrintStream notes = new PrintStream(new Capped(new FileOutputStream(FileDescriptor.err)), true, "UTF-8");
        BufferedReader in = new BufferedReader(new InputStreamReader(System.in, StandardCharsets.US_ASCII));
        System.setOut(notes);
        System.setErr(notes);
        System.setIn(new ByteArrayInputStream(new byte[0]));
        gate = new Gate(Path.of(args[0]));

        Thread student = Thread.currentThread();
        Thread watchdog = new Thread(() -> watch(student), "watchdog");
        watchdog.setDaemon(true);
        watchdog.start();

        Link link = new Link();
        try {
            enter();
            Class<?> c = Class.forName(args[1], true, gate);
            if (!FlyerProgram.class.isAssignableFrom(c) || Modifier.isAbstract(c.getModifiers())) {
                fail("not_a_program", null, args[1]);
            }
            program = (FlyerProgram) c.getDeclaredConstructor().newInstance();
            leave();
        } catch (NoSuchMethodException | IllegalAccessException e) {
            fail("bad_constructor", null, args[1]);
        } catch (Throwable t) {
            report(t);
        }
        if (gate.usesRandom) toHost.println("W uses_random");
        toHost.println("R");
        toHost.flush();

        double[] readings = new double[Link.READINGS];
        StringBuilder out = new StringBuilder(128);
        for (String line; (line = in.readLine()) != null; ) {
            int point = line.charAt(2) - '0';
            for (int i = 0; i < readings.length; i++) {
                int at = 4 + 17 * i;
                readings[i] = Double.longBitsToDouble(Long.parseUnsignedLong(line, at, at + 16, 16));
            }
            link.update(readings, point);
            try {
                enter();
                program.loop(link.flyer);
                leave();
            } catch (Throwable t) {
                report(t);
            }
            if (link.firstBadCommand() != null) report(link.firstBadCommand());
            out.setLength(0);
            out.append('C');
            for (double v : link.command()) {
                String hex = Long.toHexString(Double.doubleToRawLongBits(v));
                out.append(' ').append("0000000000000000", 0, 16 - hex.length()).append(hex);
            }
            toHost.println(out);
            toHost.flush();
        }
    }

    private static void enter() { busySince = System.nanoTime(); }
    private static void leave() { busySince = 0; }

    /** Student code never came back: say which line it was on, then stop the process. */
    private static void watch(Thread student) {
        long call = 0;
        long cpuAtFirstSight = 0;
        while (true) {
            try {
                Thread.sleep(250);
            } catch (InterruptedException e) {
                return;
            }
            long since = busySince;
            long wall = System.nanoTime() - since;
            if (since == 0 || wall < CPU_LIMIT_NS) continue;
            /* Judge by processor time, so a busy classroom computer is not blamed on the student. */
            long cpu = ManagementFactory.getThreadMXBean().getThreadCpuTime(student.threadId());
            if (since != call) {
                call = since;
                cpuAtFirstSight = cpu;
            } else if (cpu - cpuAtFirstSight > CPU_LIMIT_NS || wall > WALL_LIMIT_NS) {
                fail("never_finished", line(student.getStackTrace()), "");
            }
        }
    }

    private static void report(Throwable t) {
        busySince = 0;
        program = null; /* frees whatever it was holding, so there is memory to report with */
        while ((t instanceof InvocationTargetException || t instanceof ExceptionInInitializerError)
                && t.getCause() != null) {
            t = t.getCause();
        }
        StackTraceElement at = line(t.getStackTrace());
        if (t instanceof Gate.Refused) fail("not_allowed", null, t.getMessage());
        if (t instanceof OutOfMemoryError) fail("out_of_memory", at, "");
        if (t instanceof StackOverflowError) fail("calls_itself_forever", at, "");
        if (t instanceof ClassNotFoundException) fail("not_a_program", null, t.getMessage());
        if (Link.isBadCommand(t)) fail("bad_number", at, t.getMessage());
        fail("exception", at, t.getClass().getSimpleName() + ": " + t.getMessage());
    }

    /** The innermost frame that belongs to the student. */
    private static StackTraceElement line(StackTraceElement[] trace) {
        for (StackTraceElement e : trace) if (gate.studentClasses.contains(e.getClassName())) return e;
        return null;
    }

    private static void fail(String code, StackTraceElement at, String detail) {
        String clean = detail.replaceAll("[\\p{Cntrl}]", " ");
        if (clean.length() > 300) clean = clean.substring(0, 300);
        toHost.print("E " + code + "\t" + (at == null ? "" : at.getFileName()) + "\t"
                + (at == null ? 0 : at.getLineNumber()) + "\t" + clean + "\n");
        toHost.flush();
        Runtime.getRuntime().halt(3);
    }

    /** Passes on the first 16 KB a program prints and quietly drops the rest. */
    private static final class Capped extends OutputStream {
        private final OutputStream to;
        private int left = 16 * 1024;

        Capped(OutputStream to) { this.to = to; }

        @Override public void write(int b) {
            if (left <= 0) return;
            left--;
            try {
                to.write(b);
            } catch (java.io.IOException e) {
                left = 0;
            }
        }
    }
}
