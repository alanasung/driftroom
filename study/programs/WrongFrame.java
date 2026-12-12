import driftroom.Flyer;
import driftroom.FlyerProgram;
import driftroom.Vec3;

/** Mistake: forgets that the fans turn with the robot. */
public class WrongFrame extends FlyerProgram {
    static final double PUSH = 0.86;
    static final double BRAKE = 4.02;
    static final double TURN = 0.04;
    static final double STEADY = 0.12;

    @Override
    public void loop(Flyer me) {
        Vec3 wanted = me.toGoal().times(PUSH).minus(me.velocity().times(BRAKE));
        me.push(wanted);
        me.turn(me.aimError().times(TURN).minus(me.spin().times(STEADY)));
    }
}
