import driftroom.Flyer;
import driftroom.FlyerProgram;
import driftroom.Vec3;

/** Plans the whole flight from the start position: push for half the time, brake for the other half. */
public class ByTheClock extends FlyerProgram {
    static final double FORCE = 0.1;
    static final double MASS = 9.58;
    static final double TURN = 0.04;
    static final double STEADY = 0.12;
    private int point;
    private double began;
    private Vec3 path;

    @Override
    public void loop(Flyer me) {
        if (me.point() != point) {
            point = me.point();
            began = me.time();
            path = me.toGoal();
        }
        double half = Math.sqrt(path.length() * MASS / FORCE); // from d = a t^2 / 2, twice
        double t = me.time() - began;
        if (t < 2 * half) {
            double way = t < half ? FORCE : -FORCE;
            me.push(me.toRobotFrame(path.direction().times(way)));
        }
        me.turn(me.aimError().times(TURN).minus(me.spin().times(STEADY)));
    }
}
