import driftroom.Flyer;
import driftroom.FlyerProgram;
import driftroom.Vec3;

/** Mistake: changes the aiming error to degrees but keeps a multiplier meant for radians. */
public class DegreesGain extends FlyerProgram {
    static final double PUSH = 0.3;
    static final double BRAKE = 2.4;
    static final double TURN = 0.04;
    static final double STEADY = 0.12;
    static final boolean SPIN_TOO = false;

    @Override
    public void loop(Flyer me) {
        Vec3 wanted = me.toGoal().times(PUSH).minus(me.velocity().times(BRAKE));
        me.push(me.toRobotFrame(wanted));
        Vec3 error = me.aimError().times(180 / Math.PI);
        Vec3 spin = SPIN_TOO ? me.spin().times(180 / Math.PI) : me.spin();
        me.turn(error.times(TURN).minus(spin.times(STEADY)));
    }
}
