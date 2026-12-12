import driftroom.Flyer;
import driftroom.FlyerProgram;
import driftroom.Vec3;

/** Not wrong in itself: works out the speed from two positions instead of reading velocity(). */
public class OwnSpeed extends FlyerProgram {
    static final double PUSH = 0.86;
    static final double BRAKE = 4.02;
    static final double TURN = 0.04;
    static final double STEADY = 0.12;
    private Vec3 before;

    @Override
    public void loop(Flyer me) {
        Vec3 here = me.position();
        Vec3 speed = before == null ? Vec3.ZERO : here.minus(before).times(5); // 5 calls a second
        before = here;
        Vec3 wanted = me.toGoal().times(PUSH).minus(speed.times(BRAKE));
        me.push(me.toRobotFrame(wanted));
        me.turn(me.aimError().times(TURN).minus(me.spin().times(STEADY)));
    }
}
