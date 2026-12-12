import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import javax.tools.JavaCompiler;
import javax.tools.ToolProvider;

/** Builds every program in grid.csv and lists the runs of the study as a job file. */
public final class Jobs {
    static final String[] FEATURES = {"fine", "turning", "walls", "limits", "lag", "air", "delay", "noise"};
    /** Assumed parameters, halved and doubled where that makes sense. */
    static final String[] SETTINGS = {
        "lag=0.075", "lag=0.3", "delay=0.4",
        "pos_sigma=0.01415,pos_white=0.0045,att_sigma=0.00795,att_white=0.0025,vel_sigma=0.0025,gyro_sigma=0.001",
        "pos_sigma=0.0566,pos_white=0.018,att_sigma=0.0318,att_white=0.01,vel_sigma=0.01,gyro_sigma=0.004",
        "pos_tau=30,att_tau=30", "cooling_push=0", "cooling_push=0.034", "module_thrust=0.64", "bump_speed=0.2",
    };

    public static void main(String[] args) throws IOException {
        Path out = Path.of(args[0]);
        int seeds = Integer.parseInt(args[1]);
        String sdk = args[2];
        Path grid = Path.of(args[3]);
        int first = Integer.parseInt(args[4]);
        JavaCompiler javac = ToolProvider.getSystemJavaCompiler();
        List<String> rows = Files.readAllLines(grid);
        List<String[]> programs = new ArrayList<>();
        for (String row : rows.subList(1, rows.size())) {
            String[] c = row.split(",", 4);
            String label = c[0] + "/" + c[2];
            Path dir = out.resolve(label.replace(' ', '_'));
            Files.createDirectories(dir);
            String source = Files.readString(Path.of("study/programs/" + c[1] + ".java"));
            for (String kv : c[3].split(" ")) {
                String[] p = kv.split("=");
                String changed = source.replaceFirst("(static final \\w+ " + p[0] + " = )[^;]+;", "$1" + p[1] + ";");
                if (!changed.contains(p[0] + " = " + p[1] + ";")) throw new IOException("no constant " + p[0] + " in " + c[1]);
                source = changed;
            }
            Path file = dir.resolve(c[1] + ".java");
            Files.writeString(file, source);
            if (javac.run(null, null, null, "-g", "-cp", sdk, "-d", dir.toString(), file.toString()) != 0) {
                throw new IOException(label + " did not compile");
            }
            programs.add(new String[] {dir.toString(), c[1], label});
        }

        List<String> levels = new ArrayList<>();
        StringBuilder ladder = new StringBuilder("ideal");
        levels.add("ideal");
        for (int i = 0; i < FEATURES.length - 1; i++) levels.add(ladder.append('+').append(FEATURES[i]).toString());
        levels.add("full");
        for (String f : FEATURES) if (!f.equals("noise")) levels.add("full-" + f); /* full-noise is the ladder's 8th rung */
        for (String f : FEATURES) if (!f.equals("fine")) levels.add("ideal+" + f); /* ideal+fine is its 2nd */

        List<String> jobs = new ArrayList<>();
        for (String[] p : programs) {
            for (int s = first; s < first + seeds; s++) {
                for (String level : levels) jobs.add(String.join("\t", p[0], p[1], p[2], level, "", Integer.toString(s)));
                for (String set : SETTINGS) jobs.add(String.join("\t", p[0], p[1], p[2], "full", set, Integer.toString(s)));
            }
        }
        Files.write(out.resolve("jobs.tsv"), jobs);
        System.out.printf(Locale.ROOT, "%d programs, %d levels, %d settings, %d starts: %d runs%n",
                programs.size(), levels.size(), SETTINGS.length, seeds, jobs.size());
    }
}
