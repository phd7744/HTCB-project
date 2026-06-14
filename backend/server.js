const express = require("express");
const mongoose = require("mongoose");

const app = express();
app.use(express.json());

// MongoDB Local
mongoose.connect(
  "mongodb://127.0.0.1:27017/smart_parking"
)
.then(() => {
  console.log("MongoDB Connected");
})
.catch((err) => {
  console.log("MongoDB Error:", err);
});

const Parking = mongoose.model("Parking", {
  slotId: String,
  nodeId: Number,
  occupied: Boolean,
  time: {
    type: Date,
    default: Date.now
  }
});

// Nhận dữ liệu từ ESP32 Main
app.post("/parking", async (req, res) => {

  console.log("Received:", req.body);

  const { slotId, nodeId, occupied } = req.body;

  const newRecord = new Parking({
    slotId,
    nodeId,
    occupied,
    time: new Date()
  });
  await newRecord.save();

  console.log("Saved!");

  res.send("OK");
});

// Xem dữ liệu
app.get("/parking", async (req, res) => {

  const data = await Parking.find();

  res.json(data);
});

app.listen(3000, () => {
  console.log("Server running");
});