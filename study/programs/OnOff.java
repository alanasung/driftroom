import driftroom.Flyer;
import driftroom.FlyerProgram;
import driftroom.Vec3;

/** Bang-bang: fans fully on or fully off along each direction, with a speed limit. */
public class OnOff extends FlyerProgram {
    static final double FORCE = 0.2;
    static final double BAND = 0.04;
    static final double TURN = 0.04;
    static final double STEADY = 0.12;

    @Override
    public void loop(Flyer me) {
        Vec3 d = me.toGoal();
        Vec3 v = me.velocity();
        Vec3 wanted = new Vec3(choose(d.x, v.x), choose(d.y, v.y), choose(d.z, v.z));
        me.push(me.toRobotFrame(wanted));
        me.turn(me.aimError().times(TURN).minus(me.spin().times(STEADY)));
    }

    private static double choose(double distance, double speed) {
        if (Math.abs(distance) > BAND) {
            double towards = Math.signum(distance);
            return speed * towards < 0.1 ? FORCE * towards : 0;
        }
        return Math.abs(speed) > 0.01 ? -FORCE * Math.signum(speed) : 0;
    }
}
