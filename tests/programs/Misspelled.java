// expect: compile
import driftroom.*;
public class Misspelled extends FlyerProgram {
    public void loop(Flyer me) {
        Vec3 v = me.velosity(); // HERE
        me.push(v.times(-1));
    }
}
