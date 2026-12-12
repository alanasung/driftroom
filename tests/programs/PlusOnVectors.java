// expect: compile
import driftroom.*;
public class PlusOnVectors extends FlyerProgram {
    public void loop(Flyer me) {
        me.push(me.toGoal() - me.velocity()); // HERE
    }
}
