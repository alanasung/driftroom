import driftroom.Flyer;
import driftroom.FlyerProgram;
import driftroom.Vec3;

/** Mistake: "within CLOSE degrees is good enough", but the angle is in radians, so it never turns. */
public class DegreesLimit extends FlyerProgram {
    static final double PUSH = 0.3;
    static final double BRAKE = 2.4;
    static final double TURN = 0.04;
    static final double STEADY = 0.12;
    static final double CLOSE = 10;

    @Override
    public void loop(Flyer me) {
        Vec3 wanted = me.toGoal().times(PUSH).minus(me.velocity().times(BRAKE));
        me.push(me.toRobotFrame(wanted));
        Vec3 error = me.aimError();
        if (error.length() > CLOSE) {
            me.turn(error.times(TURN).minus(me.spin().times(STEADY)));
        } else {
            me.turn(me.spin().times(-STEADY));
        }
    }
}
