// expect: barely_pushed
import driftroom.*;
import java.util.Random;
public class SeededRandom extends FlyerProgram {
    Random r = new Random(42);
    public void loop(Flyer me) { me.push(0.001 * r.nextDouble(), 0, 0); }
}
