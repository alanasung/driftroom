import driftroom.Flyer;
import driftroom.FlyerProgram;
import driftroom.Vec3;

/** Mistake: cruises to the goal, switches off there, and expects to stop. */
public class NoBrakes extends FlyerProgram {
    static final double FORCE = 0.2;
    static final double CRUISE = 0.08;
    static final double TURN = 0.04;
    static final double STEADY = 0.12;

    @Override
    public void loop(Flyer me) {
        Vec3 d = me.toGoal();
        if (d.length() > 0.1 && me.velocity().length() < CRUISE) {
            me.push(me.toRobotFrame(d.direction().times(FORCE)));
        }
        me.turn(me.aimError().times(TURN).minus(me.spin().times(STEADY)));
    }
}
