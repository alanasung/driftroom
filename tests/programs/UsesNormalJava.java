// expect: barely_pushed
// Everything a careful student might use must get through the gate: strings, lists, lambdas,
// streams, enums, switch, records, inner classes.
import driftroom.*;
import java.util.*;

public class UsesNormalJava extends FlyerProgram {
    enum Phase { GO, STOP }
    record Seen(double time, Vec3 where) { }
    static class Helper { double half(double v) { return v / 2; } }

    private final List<Seen> seen = new ArrayList<>();
    private final Map<Phase, Integer> count = new HashMap<>();
    private Phase phase = Phase.GO;

    public void loop(Flyer me) {
        seen.add(new Seen(me.time(), me.position()));
        count.merge(phase, 1, Integer::sum);
        switch (phase) {
            case GO -> { if (me.time() > 2) phase = Phase.STOP; }
            case STOP -> { }
        }
        double mean = seen.stream().mapToDouble(s -> s.where().x).average().orElse(0);
        String text = "t=" + me.time() + " " + phase + " " + String.format("%.2f", mean);
        if (me.time() < 0.5) System.out.println(text);
        me.push(new Helper().half(0.0001), 0, 0);
    }
}
