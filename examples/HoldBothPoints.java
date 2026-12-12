import driftroom.Flyer;
import driftroom.FlyerProgram;
import driftroom.Vec3;

/** Push towards the goal, and push back against your own speed so that you stop there. */
public class HoldBothPoints extends FlyerProgram {
    static final double PUSH = 0.3;   // newtons for each metre away from the goal
    static final double BRAKE = 2.4;  // newtons for each metre per second of speed
    static final double TURN = 0.04;  // newton-metres for each radian of aiming error
    static final double STEADY = 0.12; // newton-metres for each radian per second of spin

    @Override
    public void loop(Flyer me) {
        Vec3 wanted = me.toGoal().times(PUSH).minus(me.velocity().times(BRAKE));
        me.push(me.toRobotFrame(wanted)); // the fans are bolted to the robot, so use its directions
        me.turn(me.aimError().times(TURN).minus(me.spin().times(STEADY)));
    }
}
