package driftroom;

/** Lets the runner feed a {@link Flyer}. Student programs are refused if they mention this class. */
public final class Link {
    public static final int READINGS = 20;
    public final Flyer flyer = new Flyer();

    public void update(double[] readings, int point) { flyer.update(readings, point); }
    public double[] command() { return flyer.command(); }
    public RuntimeException firstBadCommand() { return flyer.firstBadCommand(); }
    public static boolean isBadCommand(Throwable t) { return t instanceof Flyer.BadCommandException; }
}
