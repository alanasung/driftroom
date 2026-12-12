// expect: barely_pushed
import driftroom.*;
public class Prints extends FlyerProgram {
    public void loop(Flyer me) {
        for (int i = 0; i < 2000; i++) System.out.println("C 0000000000000000 position is " + me.position());
    }
}
