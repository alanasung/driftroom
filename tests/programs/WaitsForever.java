// expect: never_finished
import driftroom.*;
public class WaitsForever extends FlyerProgram {
    public void loop(Flyer me) {
        while (me.toGoal().length() > 0.1) { // HERE
            me.push(0.1, 0, 0); // OR HERE
        }
    }
}
