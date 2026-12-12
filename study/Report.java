import java.io.IOException;
import java.io.PrintWriter;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Random;
import java.util.TreeMap;
import java.util.function.Function;
import java.util.function.Predicate;

/** Turns results/study_runs.csv into the summary tables, the figures and the README's numbers. */
public final class Report {
    record Run(String program, String level, String settings, int seed, boolean pass, String reason, double seconds) {
        String kind() { return program.substring(0, program.indexOf('/')); }
    }

    /** One simpler level (or changed setting) compared with the reference, pair by pair. */
    record Flips(String name, String level, int pairs, int passHere, int passFull, int falsePass, int falseFail,
                 double rate, double lo, double hi, int programs) { }

    static final String[] KINDS = {"balanced", "own speed", "on-off", "by the clock", "spring only", "no brakes",
        "wrong frame", "degrees gain", "degrees limit"};
    static final Map<String, String> FEATURES = new LinkedHashMap<>();
    static {
        FEATURES.put("fine", "small accurate time steps");
        FEATURES.put("turning", "turning");
        FEATURES.put("walls", "walls");
        FEATURES.put("limits", "fan limits");
        FEATURES.put("lag", "thrust lag");
        FEATURES.put("air", "drag, airflow, cooling fan");
        FEATURES.put("delay", "delayed readings");
        FEATURES.put("noise", "noisy readings");
    }
    /* Which reports count as finding the planted mistake. */
    static final Map<String, List<String>> PLANTED = Map.of(
        "spring only", List.of("no_brakes"), "no brakes", List.of("no_brakes"),
        "wrong frame", List.of("wrong_frame"),
        "degrees gain", List.of("turn_too_strong", "spin_not_stopped"),
        "degrees limit", List.of("never_turned", "turn_too_strong", "spin_not_stopped"));

    static Map<String, Run> index = new LinkedHashMap<>();
    static List<String> programs = new ArrayList<>();
    static List<Integer> seeds = new ArrayList<>();

    public static void main(String[] args) throws IOException {
        Path results = Path.of("results");
        List<String> lines = Files.readAllLines(results.resolve("study_runs.csv"));
        if (!lines.get(0).equals("program,level,settings,seed,verdict,reason,seconds")) throw new IOException("columns");
        for (String line : lines.subList(1, lines.size())) {
            String[] c = line.split(",", -1);
            Run r = new Run(c[0], c[1], c[2], Integer.parseInt(c[3]), c[4].equals("pass"), c[5], Double.parseDouble(c[6]));
            /* Without fan limits an unstable program can run away until it asks for over a million
             * newtons, which the referee refuses. That is a failure like any other. A crash or a
             * timeout would mean the study itself is broken. */
            if (c[4].equals("error") && !c[5].equals("bad_number")) throw new IOException("a study program crashed: " + line);
            if (index.put(key(r.program, r.level, r.settings, r.seed), r) != null) throw new IOException("twice: " + line);
            if (!programs.contains(r.program)) programs.add(r.program);
            if (!seeds.contains(r.seed)) seeds.add(r.seed);
        }

        List<String> ladder = new ArrayList<>(List.of("ideal"));
        for (String f : FEATURES.keySet()) ladder.add(ladder.get(ladder.size() - 1) + "+" + f);
        String fullMinusNoise = ladder.get(ladder.size() - 2);
        ladder.set(ladder.size() - 1, "full");

        List<Flips> minus = new ArrayList<>();
        List<Flips> plus = new ArrayList<>();
        for (Map.Entry<String, String> f : FEATURES.entrySet()) {
            String k = f.getKey();
            minus.add(compare("without " + f.getValue(), k.equals("noise") ? fullMinusNoise : "full-" + k, ""));
            plus.add(compare("ideal with " + f.getValue(), "ideal+" + k, ""));
        }
        Flips ideal = compare("ideal (none of the eight)", "ideal", "");
        List<Flips> steps = new ArrayList<>();
        for (String l : ladder) steps.add(compare(l, l, ""));
        List<Flips> settings = new ArrayList<>();
        for (Map.Entry<String, String> s : SETTINGS.entrySet()) settings.add(compare(s.getValue(), "full", s.getKey()));

        try (PrintWriter w = csv(results.resolve("flips.csv"),
                "group,name,level,pairs,pass_here,pass_full,false_pass,false_fail,false_pass_rate,ci_low,ci_high,programs_flipped")) {
            for (Flips f : minus) row(w, "full minus one", f);
            for (Flips f : plus) row(w, "ideal plus one", f);
            for (Flips f : steps) row(w, "ladder", f);
            for (Flips f : settings) row(w, "setting", f);
        }
        try (PrintWriter w = csv(results.resolve("pass_by_kind.csv"), "kind,level,passes,runs")) {
            for (String k : KINDS) for (String l : levels()) {
                w.printf(Locale.ROOT, "%s,%s,%d,%d%n", k, l, count(k, l, r -> r.pass), count(k, l, r -> true));
            }
        }
        Map<String, Map<String, Integer>> told = new TreeMap<>();
        for (Run r : index.values()) {
            if (r.level.equals("full") && r.settings.isEmpty() && !r.pass) {
                told.computeIfAbsent(r.kind(), k -> new TreeMap<>()).merge(r.reason, 1, Integer::sum);
            }
        }
        try (PrintWriter w = csv(results.resolve("diagnosis.csv"), "kind,reported_cause,runs")) {
            for (var k : told.entrySet()) for (var c : k.getValue().entrySet()) {
                w.printf("%s,%s,%d%n", k.getKey(), c.getKey(), c.getValue());
            }
        }

        Files.writeString(results.resolve("pass_by_level.svg"), heatmap(ladder));
        Files.writeString(results.resolve("false_passes.svg"), bars(minus));

        StringBuilder md = new StringBuilder();
        md.append("| Simplification | Passes there | of which fail at full | Share (95 % interval) | Fails there, passes at full | Programs affected |\n|---|---:|---:|---:|---:|---:|\n");
        for (Flips f : minus) md.append(mdRow(f));
        md.append(mdRow(ideal));
        replace("flips", md.toString());

        md.setLength(0);
        md.append("| Kind of program | ").append(String.join(" | ", "ideal", "full")).append(" | What fails at full was told |\n|---|---:|---:|---|\n");
        for (String k : KINDS) {
            StringBuilder t = new StringBuilder();
            told.getOrDefault(k, Map.of()).entrySet().stream().sorted((a, b) -> b.getValue() - a.getValue())
                .forEach(e -> t.append(t.isEmpty() ? "" : ", ").append(e.getKey().replace('_', ' ')).append(' ').append(e.getValue()));
            md.append(String.format(Locale.ROOT, "| %s | %d of %d | %d of %d | %s |%n", k, count(k, "ideal", r -> r.pass),
                    count(k, "ideal", r -> true), count(k, "full", r -> r.pass), count(k, "full", r -> true), t));
        }
        int hit = 0;
        int of = 0;
        for (var p : PLANTED.entrySet()) for (var c : told.getOrDefault(p.getKey(), Map.of()).entrySet()) {
            of += c.getValue();
            if (p.getValue().contains(c.getKey())) hit += c.getValue();
        }
        md.append(String.format("%nOf %d failed runs at `full` with a planted mistake, the first cause reported was that mistake in %d (%.0f %%).%n", of, hit, 100.0 * hit / of));
        replace("kinds", md.toString());

        md.setLength(0);
        md.append("| Changed at full | Passes | Verdicts that changed |\n|---|---:|---:|\n");
        md.append(String.format("| (defaults) | %d of %d | |%n", ideal.passFull, ideal.pairs));
        for (Flips f : settings) md.append(String.format("| %s | %d | %d |%n", f.name, f.passHere, f.falsePass + f.falseFail));
        replace("settings", md.toString());
        replace("validation", validation(results));
        replace("limits", limits(results));
        String said = Files.readString(results.resolve("messages.txt"));
        List<String> shown = new ArrayList<>();
        for (String program : List.of("WaitsForever", "Misspelled", "ZeroDirection", "WrongFrame")) {
            int from = said.indexOf("$ driftroom run " + program + ".java");
            int to = said.indexOf("\n\n$ ", from);
            if (from < 0 || to < 0) throw new IOException("no message for " + program);
            shown.add(said.substring(from, to));
        }
        replace("messages", "```\n" + String.join("\n\n", shown) + "\n```\n");
        replace("class", "```\n" + Files.readString(results.resolve("class_demo.txt")) + "```\n");
        System.out.printf("%d runs, %d programs, %d starts%n", index.size(), programs.size(), seeds.size());
    }

    static final Map<String, String> SETTINGS = new LinkedHashMap<>();
    static {
        SETTINGS.put("lag=0.075", "lag 0.075 s (half)");
        SETTINGS.put("lag=0.3", "lag 0.3 s (double)");
        SETTINGS.put("delay=0.4", "delay 0.4 s (double)");
        SETTINGS.put("pos_sigma=0.01415;pos_white=0.0045;att_sigma=0.00795;att_white=0.0025;vel_sigma=0.0025;gyro_sigma=0.001", "half the sensor error");
        SETTINGS.put("pos_sigma=0.0566;pos_white=0.018;att_sigma=0.0318;att_white=0.01;vel_sigma=0.01;gyro_sigma=0.004", "double the sensor error");
        SETTINGS.put("pos_tau=30;att_tau=30", "sensor error wanders over 30 s, not 10 s");
        SETTINGS.put("cooling_push=0", "no cooling-fan push");
        SETTINGS.put("cooling_push=0.034", "double the cooling-fan push");
        SETTINGS.put("module_thrust=0.64", "half as much thrust again");
        SETTINGS.put("bump_speed=0.2", "bump limit 0.2 m/s (double)");
    }

    static String key(String program, String level, String settings, int seed) {
        return program + "|" + level + "|" + settings + "|" + seed;
    }

    static List<String> levels() {
        return index.values().stream().filter(r -> r.settings.isEmpty()).map(Run::level).distinct().toList();
    }

    static int count(String kind, String level, Predicate<Run> what) {
        return (int) index.values().stream().filter(r -> r.level.equals(level) && r.settings.isEmpty()
                && r.kind().equals(kind) && what.test(r)).count();
    }

    static Flips compare(String name, String level, String settings) {
        int n = programs.size();
        int[] passHere = new int[n];
        int[] falsePass = new int[n];
        int pairs = 0;
        int passFull = 0;
        int falseFail = 0;
        int flipped = 0;
        for (int i = 0; i < n; i++) {
            int before = falseFail;
            for (int s : seeds) {
                Run here = index.get(key(programs.get(i), level, settings, s));
                Run full = index.get(key(programs.get(i), "full", "", s));
                if (here == null || full == null) throw new IllegalStateException("missing run: " + programs.get(i) + " " + level + " " + settings + " " + s);
                pairs++;
                if (here.pass) passHere[i]++;
                if (full.pass) passFull++;
                if (here.pass && !full.pass) falsePass[i]++;
                if (!here.pass && full.pass) falseFail++;
            }
            if (falsePass[i] > 0 || falseFail > before) flipped++;
        }
        /* Resample programs, not runs: ten starts of one program are not independent. */
        Random random = new Random(1);
        double[] rates = new double[10000];
        for (int b = 0; b < rates.length; b++) {
            int p = 0;
            int f = 0;
            for (int i = 0; i < n; i++) {
                int k = random.nextInt(n);
                p += passHere[k];
                f += falsePass[k];
            }
            rates[b] = p == 0 ? 0 : (double) f / p;
        }
        Arrays.sort(rates);
        int p = Arrays.stream(passHere).sum();
        int f = Arrays.stream(falsePass).sum();
        return new Flips(name, level, pairs, p, passFull, f, falseFail, p == 0 ? 0 : (double) f / p,
                rates[249], rates[9749], flipped);
    }

    static PrintWriter csv(Path p, String header) throws IOException {
        PrintWriter w = new PrintWriter(Files.newBufferedWriter(p));
        w.println(header);
        return w;
    }

    static void row(PrintWriter w, String group, Flips f) {
        w.printf(Locale.ROOT, "%s,\"%s\",%s,%d,%d,%d,%d,%d,%.4f,%.4f,%.4f,%d%n", group, f.name, f.level, f.pairs, f.passHere,
                f.passFull, f.falsePass, f.falseFail, f.rate, f.lo, f.hi, f.programs);
    }

    static String mdRow(Flips f) {
        return String.format(Locale.ROOT, "| %s | %d | %d | %.0f %% (%.0f to %.0f) | %d | %d of %d |%n", f.name, f.passHere,
                f.falsePass, 100 * f.rate, 100 * f.lo, 100 * f.hi, f.falseFail, f.programs, programs.size());
    }

    static String validation(Path results) throws IOException {
        StringBuilder md = new StringBuilder("| Case | Method | Finest step | Error | Measured order |\n|---|---|---:|---:|---:|\n");
        List<String> lines = Files.readAllLines(results.resolve("validation.csv"));
        for (int i = 1; i < lines.size(); i++) {
            String[] c = lines.get(i).split(",", -1);
            if (!c[6].equals("ok")) throw new IOException("validation failed: " + lines.get(i));
            if (c[5].equals("reference")) continue;
            md.append(String.format(Locale.ROOT, "| %s | %s | %s s | %.1e | %s |%n", c[0], c[1], c[2],
                    Double.parseDouble(c[3]), c[4].isEmpty() ? "" : c[4]));
        }
        return md.toString();
    }

    static String limits(Path results) throws IOException {
        StringBuilder md = new StringBuilder("| Largest | Model | Model, mass centred | Published |\n|---|---:|---:|---:|\n");
        List<String> lines = Files.readAllLines(results.resolve("limits.csv"));
        for (String line : lines.subList(1, lines.size())) {
            String[] c = line.split(",", -1);
            md.append(String.format("| %s | %s | %s | %s |%n", c[0], c[1], c[2], c[3].isEmpty() ? "not given" : c[3]));
        }
        return md.toString();
    }

    /** Replace the text between two marker comments in the README. */
    static void replace(String name, String text) throws IOException {
        Path readme = Path.of("README.md");
        if (!Files.exists(readme)) { System.out.println("[" + name + "]\n" + text); return; }
        String s = Files.readString(readme);
        String begin = "<!-- " + name + ":begin -->\n";
        int a = s.indexOf(begin);
        int b = s.indexOf("<!-- " + name + ":end -->");
        if (a < 0 || b < a) throw new IOException("README has no " + name + " markers");
        Files.writeString(readme, s.substring(0, a + begin.length()) + "\n" + text + "\n" + s.substring(b));
    }

    /* ---- figures ---- */

    static final String STYLE = """
        <style>
          .bg{fill:#ffffff}.ink{fill:#191919}.soft{fill:#666666}.mark{fill:#257de0}.grid{stroke:#e4e4e4}.err{stroke:#191919}
          text{font:13px system-ui,-apple-system,"Segoe UI",sans-serif}.title{font-size:16px;font-weight:600}.small{font-size:12px}
          @media (prefers-color-scheme:dark){.bg{fill:#191919}.ink{fill:#efefef}.soft{fill:#9c9c9c}.mark{fill:#338ced}.grid{stroke:#383838}.err{stroke:#efefef}}
        """;
    static final String[] BLUES = {"#cce3fd", "#b6d5f8", "#9dc8f7", "#84b9f3", "#6aabf1", "#519ced", "#338ced", "#257de0",
        "#2370cd", "#1b64be", "#1757ac", "#0f4a96", "#0e3d7e"};

    /** Zero should fade into the background, so the scale runs the other way on a dark page. */
    static String ramp() {
        StringBuilder light = new StringBuilder();
        StringBuilder dark = new StringBuilder("  @media (prefers-color-scheme:dark){");
        int n = BLUES.length;
        for (int i = 0; i < n; i++) {
            light.append(String.format(".s%d{fill:%s}.t%d{fill:%s}", i, BLUES[i], i, i >= 6 ? "#ffffff" : "#191919"));
            dark.append(String.format(".s%d{fill:%s}.t%d{fill:%s}", i, BLUES[n - 1 - i], i, n - 1 - i >= 6 ? "#ffffff" : "#191919"));
        }
        return "  " + light + "\n" + dark + "}\n";
    }

    static String open(int w, int h, String label) {
        return String.format("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 %d %d\" width=\"%d\" height=\"%d\" role=\"img\" aria-label=\"%s\">%n%s<rect class=\"bg\" width=\"%d\" height=\"%d\"/>%n", w, h, w, h, label, STYLE + ramp() + "</style>", w, h);
    }

    static String text(double x, double y, String cls, String anchor, String s) {
        return String.format(Locale.ROOT, "<text x=\"%.1f\" y=\"%.1f\" class=\"%s\" text-anchor=\"%s\">%s</text>%n", x, y, cls, anchor, s);
    }

    static String heatmap(List<String> ladder) {
        int left = 116;
        int top = 96;
        int cw = 68;
        int ch = 34;
        String[] names = {"ideal", "+ small", "+ turning", "+ walls", "+ fan", "+ thrust", "+ air", "+ delay", "+ noise"};
        String[] second = {"", "steps", "", "", "limits", "lag", "", "", "= full"};
        StringBuilder s = new StringBuilder(open(left + 9 * cw + 20, top + 9 * ch + 44, "Share of runs that pass, by kind of program and simulator level"));
        s.append(text(16, 26, "title ink", "start", "Programs that pass in a simple simulator stop passing as it gets more real"));
        s.append(text(16, 46, "small soft", "start", "Percent of runs that pass (six programs of each kind, " + seeds.size() + " starts). Each column adds one feature to the one before."));
        for (int j = 0; j < 9; j++) {
            s.append(text(left + (j + 0.5) * cw, top - 22, "small ink", "middle", names[j]));
            s.append(text(left + (j + 0.5) * cw, top - 8, "small ink", "middle", second[j]));
        }
        for (int i = 0; i < KINDS.length; i++) {
            s.append(text(left - 10, top + (i + 0.5) * ch + 4, "ink", "end", KINDS[i]));
            for (int j = 0; j < 9; j++) {
                int pass = count(KINDS[i], ladder.get(j), r -> r.pass);
                int runs = count(KINDS[i], ladder.get(j), r -> true);
                double share = (double) pass / runs;
                int step = (int) Math.round(share * (BLUES.length - 1));
                s.append(String.format(Locale.ROOT, "<g><title>%s at %s: %d of %d pass</title><rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" rx=\"3\" class=\"s%d\"/>",
                        KINDS[i], ladder.get(j), pass, runs, left + j * cw + 1, top + i * ch + 1, cw - 2, ch - 2, step));
                s.append(String.format(Locale.ROOT, "<text x=\"%.1f\" y=\"%.1f\" text-anchor=\"middle\" class=\"t%d\">%.0f</text></g>%n",
                        left + (j + 0.5) * cw, top + (i + 0.5) * ch + 4.5, step, 100 * share));
            }
        }
        s.append(text(16, top + 9 * ch + 28, "small soft", "start", "The top four kinds are sound or at least reasonable designs. The other five contain a planted mistake."));
        return s.append("</svg>\n").toString();
    }

    static String bars(List<Flips> flips) {
        int left = 200;
        int top = 84;
        int width = 420;
        int rh = 34;
        double max = 0.1;
        for (Flips f : flips) max = Math.max(max, f.hi);
        max = Math.ceil(max * 10) / 10;
        double scale = width / max;
        StringBuilder s = new StringBuilder(open(left + width + 120, top + flips.size() * rh + 60, "False passes caused by leaving out one feature"));
        s.append(text(16, 26, "title ink", "start", "What each simplification hides"));
        s.append(text(16, 46, "small soft", "start", "Of the runs that pass with one feature left out, the percent that fail in the full simulator."));
        s.append(text(16, 62, "small soft", "start", "Lines: 95 % interval from resampling programs."));
        double tick = max > 0.5 ? 0.2 : 0.1;
        for (double t = 0; t <= max + 1e-9; t += tick) {
            double x = left + t * scale;
            s.append(String.format(Locale.ROOT, "<line class=\"grid\" x1=\"%.1f\" x2=\"%.1f\" y1=\"%d\" y2=\"%d\"/>%n", x, x, top, top + flips.size() * rh));
            s.append(text(x, top + flips.size() * rh + 18, "small soft", "middle", String.format("%.0f %%", 100 * t)));
        }
        for (int i = 0; i < flips.size(); i++) {
            Flips f = flips.get(i);
            double y = top + (i + 0.5) * rh;
            s.append(text(left - 10, y + 4, "ink", "end", f.name.replace("without ", "no ")));
            s.append(String.format(Locale.ROOT, "<g><title>%s: %d of %d passes are false</title>", f.name, f.falsePass, f.passHere));
            if (f.falsePass > 0) {
                double w = Math.max(f.rate * scale, 4);
                s.append(String.format(Locale.ROOT, "<path class=\"mark\" d=\"M%d %.1f h%.1f a4 4 0 0 1 4 4 v8 a4 4 0 0 1 -4 4 h-%.1f z\"/>", left, y - 8, w - 4, w - 4));
                s.append(String.format(Locale.ROOT, "<line class=\"err\" stroke-width=\"1.5\" x1=\"%.1f\" x2=\"%.1f\" y1=\"%.1f\" y2=\"%.1f\"/>", left + f.lo * scale, left + f.hi * scale, y, y));
            }
            s.append("</g>\n");
            s.append(text(left + f.hi * scale + 8, y + 4, "small ink", "start", f.falsePass + " of " + f.passHere));
        }
        return s.append("</svg>\n").toString();
    }
}
