// expect: not_repeatable
import driftroom.*;
public class RandomPush extends FlyerProgram {
    public void loop(Flyer me) { me.push(0.001 * Math.random(), 0, 0); }
}
