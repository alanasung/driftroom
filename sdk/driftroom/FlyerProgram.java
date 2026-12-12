package driftroom;

/** Extend this class and write {@link #loop}. It is called five times a second. */
public abstract class FlyerProgram {
    /**
     * Read the robot's sensors, then say how hard to push and turn. The push and turn stay on
     * until the next call; if you give none, the fans stop pushing.
     */
    public abstract void loop(Flyer me);
}
