import driftroom.Flyer;
import driftroom.FlyerProgram;
import driftroom.Vec3;

/** Mistake: pushes towards the goal, harder when further away, and never brakes. */
public class SpringOnly extends FlyerProgram {
    static final double PUSH = 0.86;
    static final double TURN = 0.04;
    static final double STEADY = 0.12;

    @Override
    public void loop(Flyer me) {
        me.push(me.toRobotFrame(me.toGoal().times(PUSH)));
        me.turn(me.aimError().times(TURN).minus(me.spin().times(STEADY)));
    }
}
