// expect: bad_number
import driftroom.*;
public class ZeroDirection extends FlyerProgram {
    Vec3 last = new Vec3(0, 0, 0);
    public void loop(Flyer me) {
        Vec3 moved = me.position().minus(me.position());
        me.push(moved.direction().times(0.2)); // HERE
    }
}
