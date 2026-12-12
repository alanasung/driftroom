// expect: exception
import driftroom.*;
public class OneTooMany extends FlyerProgram {
    double[] gains = {0.1, 0.2, 0.3};
    public void loop(Flyer me) {
        double sum = 0;
        for (int i = 0; i <= 3; i++) {
            sum += gains[i]; // HERE
        }
        me.push(sum, 0, 0);
    }
}
