// expect: compile
import driftroom.*;
public class MissingSemicolon extends FlyerProgram {
    public void loop(Flyer me) {
        Vec3 push = me.toGoal().times(0.3) // HERE
        me.push(push);
    }
}
