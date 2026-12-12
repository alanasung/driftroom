package driftroom.runner;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import javax.tools.Diagnostic;
import javax.tools.DiagnosticCollector;
import javax.tools.JavaCompiler;
import javax.tools.JavaFileObject;
import javax.tools.StandardJavaFileManager;
import javax.tools.ToolProvider;

/**
 * Compiles one student file. On an error it prints {@code E compile TAB file TAB line TAB rule TAB
 * what TAB hint} for the first error only, because later ones are usually knock-on effects.
 */
public final class Compile {
    private static final List<String> NAMES = List.of("time", "point", "goal", "position", "velocity",
            "spin", "toGoal", "aimError", "toRobotFrame", "toRoomFrame", "push", "turn", "plus", "minus",
            "times", "dot", "cross", "length", "direction", "Vec3", "Flyer", "FlyerProgram", "Math",
            "double", "String", "boolean");

    public static void main(String[] args) throws IOException {
        Path source = Path.of(args[0]);
        Path out = Path.of(args[1]);
        Files.createDirectories(out);
        JavaCompiler javac = ToolProvider.getSystemJavaCompiler();
        DiagnosticCollector<JavaFileObject> problems = new DiagnosticCollector<>();
        try (StandardJavaFileManager files = javac.getStandardFileManager(problems, Locale.ENGLISH, null)) {
            boolean ok = javac.getTask(null, files, problems,
                    List.of("-d", out.toString(), "-g", "-proc:none", "-nowarn",
                            "-classpath", System.getProperty("java.class.path")),
                    null, files.getJavaFileObjects(source)).call();
            if (ok) return;
        }
        for (Diagnostic<? extends JavaFileObject> d : problems.getDiagnostics()) {
            if (d.getKind() != Diagnostic.Kind.ERROR) continue;
            String[] said = explain(d, Files.readAllLines(source));
            System.out.println(String.join("\t", "E compile", source.getFileName().toString(),
                    said[2], d.getCode().replace("compiler.err.", ""), said[0], said[1]));
            System.exit(1);
        }
        System.exit(2);
    }

    /** What went wrong, what to try, and the line to show. */
    static String[] explain(Diagnostic<?> d, List<String> source) {
        String code = d.getCode();
        String raw = d.getMessage(Locale.ENGLISH).replaceAll("\\s+", " ").trim();
        long line = Math.max(1, d.getLineNumber());
        String what;
        String hint;
        if (code.startsWith("compiler.err.expected") && raw.contains("';'")) {
            /* javac points at the end of the statement, which is the right line already. */
            what = "This line is missing a semicolon ( ; ).";
            hint = "Put a ; at the end of the line.";
        } else if (code.startsWith("compiler.err.expected")) {
            what = "Java expected to find " + raw.replace(" expected", "").replace("'", "") + " here.";
            hint = "Look for a missing or extra bracket or comma just before this spot.";
        } else if (code.contains("premature.eof")) {
            what = "The file ended while Java was still waiting for a closing } bracket.";
            hint = "Count your { and } brackets: every { needs its own }.";
            line = source.size();
        } else if (code.contains("cant.resolve")) {
            String name = group(raw, "(?:variable|method|class) (\\w+)");
            what = "Java does not know what \"" + name + "\" is.";
            String near = nearest(name, source);
            hint = near != null ? "Did you mean \"" + near + "\"? Capital letters matter."
                    : "Check the spelling, or declare it first, for example: double " + name + " = 0;";
        } else if (code.contains("prob.found.req") && raw.contains("possible lossy conversion")) {
            what = "A number with a decimal point will not fit into a whole-number (int) variable.";
            hint = "Change int to double.";
        } else if (code.contains("prob.found.req")) {
            String found = group(raw, "incompatible types: (\\S+) cannot");
            String need = group(raw, "converted to (\\S+)");
            what = need.isEmpty() ? "This is the wrong kind of value here."
                    : "This is a " + found + ", but a " + need + " is needed here.";
            hint = found.equals("Vec3") ? "A Vec3 is three numbers. Use .x, .y or .z for one of them, or .length() for its size."
                    : "Check the types on both sides of the = or inside the brackets.";
        } else if (code.contains("operator.cant.be.applied") && raw.contains("Vec3")) {
            what = "Java cannot use + - * / on a Vec3.";
            hint = "Use a.plus(b), a.minus(b) or a.times(2.0).";
        } else if (code.contains("operator.cant.be.applied")) {
            what = "That operator does not work on these kinds of values.";
            hint = "Check what is on each side of it.";
        } else if (code.contains("cant.apply.symbol")) {
            what = "The method " + group(raw, "method (\\w+)") + " was given the wrong things in its brackets.";
            hint = "It needs: " + group(raw, "required: ([^;]*?) found") + ".";
        } else if (code.contains("missing.ret.stmt")) {
            what = "This method promises an answer but can finish without a return.";
            hint = "Add a return line at the end.";
        } else if (code.contains("might.not.have.been.initialized")) {
            String name = group(raw, "variable (\\w+)");
            what = "\"" + name + "\" might be used before it has a value.";
            hint = "Give it a starting value when you declare it, for example = 0.";
        } else if (code.contains("already.defined")) {
            what = "There are two variables called \"" + group(raw, "variable (\\w+)") + "\" here.";
            hint = "To change the first one, drop the type: write x = 5; not double x = 5;";
        } else if (code.contains("does.not.override.abstract")) {
            what = "Your program has no loop method, or its first line is different from the one needed.";
            hint = "It must read exactly: public void loop(Flyer me)";
        } else if (code.contains("class.public.should.be.in.file")) {
            what = "The class name and the file name must match.";
            hint = "Rename one so that class " + group(raw, "class (\\w+)") + " is in the file "
                    + group(raw, "class (\\w+)") + ".java.";
        } else if (code.contains("unreachable")) {
            what = "Java can never get to this line.";
            hint = "Look just above for a return, a break or a while (true).";
        } else if (code.contains("unclosed.str.lit")) {
            what = "This text has no closing quote mark.";
            hint = "Add a \" where the text should end.";
        } else {
            what = "Java could not understand this line: " + raw;
            hint = "Compare it with the example programs, character by character.";
        }
        return new String[] {what, hint, Long.toString(line)};
    }

    private static String group(String text, String pattern) {
        Matcher m = Pattern.compile(pattern).matcher(text);
        return m.find() ? m.group(1) : "";
    }

    /** The closest known name within two typing slips, counting names in the student's own file. */
    private static String nearest(String name, List<String> source) {
        List<String> known = new ArrayList<>(NAMES);
        Matcher m = Pattern.compile("\\b(?:double|int|boolean|Vec3|String)\\s+(\\w+)").matcher(String.join("\n", source));
        while (m.find()) known.add(m.group(1));
        String best = null;
        int bestDistance = Math.min(3, Math.max(2, name.length() / 2));
        for (String k : known) {
            int d = distance(name, k);
            if (d > 0 && d < bestDistance) {
                best = k;
                bestDistance = d;
            }
        }
        return best;
    }

    private static int distance(String a, String b) {
        int[] row = new int[b.length() + 1];
        for (int j = 0; j < row.length; j++) row[j] = j;
        for (int i = 1; i <= a.length(); i++) {
            int diagonal = row[0];
            row[0] = i;
            for (int j = 1; j < row.length; j++) {
                int change = diagonal + (a.charAt(i - 1) == b.charAt(j - 1) ? 0 : 1);
                diagonal = row[j];
                row[j] = Math.min(change, 1 + Math.min(row[j], row[j - 1]));
            }
        }
        return row[b.length()];
    }
}
