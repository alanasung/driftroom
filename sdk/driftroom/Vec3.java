package driftroom;

/** Three numbers that belong together, such as a position, a speed or a push. Never changes. */
public final class Vec3 {
    public final double x;
    public final double y;
    public final double z;

    public static final Vec3 ZERO = new Vec3(0, 0, 0);

    public Vec3(double x, double y, double z) {
        this.x = x;
        this.y = y;
        this.z = z;
    }

    public Vec3 plus(Vec3 o) { return new Vec3(x + o.x, y + o.y, z + o.z); }
    public Vec3 minus(Vec3 o) { return new Vec3(x - o.x, y - o.y, z - o.z); }
    public Vec3 times(double k) { return new Vec3(x * k, y * k, z * k); }
    public double dot(Vec3 o) { return x * o.x + y * o.y + z * o.z; }
    public Vec3 cross(Vec3 o) {
        return new Vec3(y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x);
    }
    public double length() { return Math.sqrt(dot(this)); }

    /** Same direction, length 1. A zero vector has no direction, so that gives (NaN, NaN, NaN). */
    public Vec3 direction() { return times(1.0 / length()); }

    @Override public String toString() { return String.format("(%.3f, %.3f, %.3f)", x, y, z); }
}
