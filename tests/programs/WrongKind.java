// expect: compile
import driftroom.*;
public class WrongKind extends FlyerProgram {
    public void loop(Flyer me) {
        double far = me.toGoal(); // HERE
    }
}
