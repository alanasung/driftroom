// expect: not_repeatable
import driftroom.*;
import java.util.Random;
public class NewRandom extends FlyerProgram {
    Random r = new Random();
    public void loop(Flyer me) { me.push(0.001 * r.nextDouble(), 0, 0); }
}
