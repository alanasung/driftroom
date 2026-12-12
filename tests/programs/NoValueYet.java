// expect: exception
import driftroom.*;
public class NoValueYet extends FlyerProgram {
    Vec3 target;
    public void loop(Flyer me) {
        double far = target.minus(me.position()).length(); // HERE
        me.push(far, 0, 0);
    }
}
