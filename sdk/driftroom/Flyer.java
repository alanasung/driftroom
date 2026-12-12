package driftroom;

/**
 * The robot, as a student program sees it.
 *
 * <p>Two ways of naming directions matter. The <b>room frame</b> is fixed to the walls. The
 * <b>robot frame</b> turns with the robot: x points out of its nose. Positions and speeds are in
 * the room frame. Pushes and turns are in the robot frame, because the fans are bolted to the
 * robot. {@link #toRobotFrame} converts from one to the other.
 */
public final class Flyer {
    private double time;
    private int point = 1;
    private Vec3 goal = Vec3.ZERO;
    private Vec3 aim = Vec3.ZERO;
    private Vec3 position = Vec3.ZERO;
    private Vec3 velocity = Vec3.ZERO;
    private Vec3 spin = Vec3.ZERO;
    private double qw = 1;
    private double qx;
    private double qy;
    private double qz;

    private final double[] command = new double[6];
    private BadCommandException firstBadCommand;

    Flyer() { }

    /** Seconds since the start. */
    public double time() { return time; }
    /** Which check point you are working on: 1 or 2. */
    public int point() { return point; }
    /** Where to hold still, in metres, room frame. */
    public Vec3 goal() { return goal; }
    /** Where the robot thinks it is, in metres, room frame. */
    public Vec3 position() { return position; }
    /** How fast it is moving, in metres per second, room frame. */
    public Vec3 velocity() { return velocity; }
    /** How fast it is turning about its own axes, in RADIANS per second, robot frame. */
    public Vec3 spin() { return spin; }
    /** The arrow from the robot to the goal, room frame. */
    public Vec3 toGoal() { return goal.minus(position); }

    /**
     * The turn that would point the nose the way this check point wants: an arrow along the axis
     * to turn about, whose length is the angle in RADIANS. Robot frame.
     */
    public Vec3 aimError() {
        Vec3 want = toRobotFrame(aim);
        Vec3 axis = new Vec3(0, -want.z, want.y); /* nose cross want */
        double s = axis.length();
        double angle = Math.atan2(s, want.x);
        if (s < 1e-9) return want.x > 0 ? Vec3.ZERO : new Vec3(0, 0, Math.PI);
        return axis.times(angle / s);
    }

    /** Rewrites a room-frame arrow in the robot's own directions. */
    public Vec3 toRobotFrame(Vec3 v) { return rotate(-qx, -qy, -qz, v); }
    /** Rewrites a robot-frame arrow in the room's directions. */
    public Vec3 toRoomFrame(Vec3 v) { return rotate(qx, qy, qz, v); }

    private Vec3 rotate(double x, double y, double z, Vec3 v) {
        Vec3 u = new Vec3(x, y, z);
        Vec3 t = u.cross(v).times(2);
        return v.plus(t.times(qw)).plus(u.cross(t));
    }

    /** Push with this many newtons, robot frame. The fans give at most about 0.8 forwards. */
    public void push(Vec3 newtons) { set(0, "push", newtons); }
    public void push(double x, double y, double z) { push(new Vec3(x, y, z)); }
    /** Turn with this torque in newton-metres, robot frame. The fans give at most about 0.07. */
    public void turn(Vec3 torque) { set(3, "turn", torque); }
    public void turn(double x, double y, double z) { turn(new Vec3(x, y, z)); }

    private void set(int at, String what, Vec3 v) {
        double[] n = {v.x, v.y, v.z};
        for (int i = 0; i < 3; i++) {
            if (Double.isNaN(n[i]) || Double.isInfinite(n[i]) || Math.abs(n[i]) > 1e6) {
                BadCommandException bad = new BadCommandException(what + " " + "xyz".charAt(i) + " " + n[i]);
                if (firstBadCommand == null) firstBadCommand = bad;
                throw bad;
            }
            command[at + i] = n[i];
        }
    }

    /** Thrown by push and turn. Remembered too, so catching it does not hide it. */
    static final class BadCommandException extends IllegalArgumentException {
        private static final long serialVersionUID = 1;
        BadCommandException(String what) { super(what); }
    }

    /* ---- used by the runner through Link, not visible to student programs ---- */

    void update(double[] v, int newPoint) {
        point = newPoint;
        time = v[0];
        goal = new Vec3(v[1], v[2], v[3]);
        aim = new Vec3(v[4], v[5], v[6]);
        position = new Vec3(v[7], v[8], v[9]);
        velocity = new Vec3(v[10], v[11], v[12]);
        qw = v[13];
        qx = v[14];
        qy = v[15];
        qz = v[16];
        spin = new Vec3(v[17], v[18], v[19]);
        java.util.Arrays.fill(command, 0);
    }

    double[] command() { return command; }
    RuntimeException firstBadCommand() { return firstBadCommand; }
}
