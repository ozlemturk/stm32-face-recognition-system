import cv2
import dlib
import face_recognition
import serial
import time

# ACK and NACK values used for communication with STM32
ACK = 0x00  # Packet accepted
NACK = 0x01  # Packet rejected
MAX_RETRY = 3  # Maximum number of transmission attempts


# CRC-8 calculation function
def crc8(data):
    crc = 0x00  # Initial CRC value

    crc ^= data  # XOR the CRC value with the input data

    # One byte consists of 8 bits, so we repeat this process 8 times
    for i in range(8):

        # Check if the most significant bit (MSB) is 1
        if crc & 0x80:

            # Shift left and XOR with the polynomial (0x07)
            # Use 0xFF to keep the result within 8 bits
            crc = ((crc << 1) ^ 0x07) & 0xFF

        else:
            crc = (crc << 1) & 0xFF

    return crc


# Establish UART communication with STM32 using the USB-to-TTL converter
# COM7, 9600 baud rate, 8N1 configuration
stm = serial.Serial("COM7", 9600, timeout=1)

time.sleep(1)


# Function to send a packet and check the response from STM32
def send_packet(status):

    # Convert the status character to its ASCII value
    data = ord(status)

    # Calculate CRC for the data byte
    crc = crc8(data)

    # The packet consists of 3 bytes:
    # Header: Indicates the beginning of the packet
    # Data: Contains the face recognition result
    # CRC: Used to detect errors in the data
    packet = bytes([0xAA, data, crc])

    # Try to send the packet up to 3 times
    for attempt in range(MAX_RETRY):

        # Send the packet to STM32 through UART
        stm.write(packet)

        # Print the transmitted bytes in hexadecimal format
        print("TX:", packet.hex(" ").upper())

        # Wait for a one-byte response from STM32
        response = stm.read(1)

        # If ACK is received, the packet was accepted
        if response == bytes([ACK]):
            print("RX: ACK - Paket basarili")
            return True

        # If NACK is received, send the packet again
        elif response == bytes([NACK]):
            print("RX: NACK - Paket tekrar gonderiliyor")

        # If no response is received within 1 second
        elif response == b'':
            print("TIMEOUT - Cevap gelmedi")

        # If the response is neither ACK nor NACK
        else:
            print("Gecersiz cevap")

    # All transmission attempts failed
    print("COMMUNICATION ERROR")
    return False


# Initialize the face detector
detector = dlib.get_frontal_face_detector()

# Load the reference image and generate its face encoding
ozlem = face_recognition.load_image_file("ozlem.jpg")
ozlem_enc = face_recognition.face_encodings(ozlem)[0]

# Open the default camera
cap = cv2.VideoCapture(0, cv2.CAP_DSHOW)

while True:

    # Read a frame from the camera
    ret, frame = cap.read()

    if not ret:
        print("Kamera hatasi")
        break

    # Flip the frame horizontally
    frame = cv2.flip(frame, 1)

    # OpenCV uses BGR, but face_recognition requires RGB
    rgb_frame = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)

    face_loc = []

    # Detect faces in the current frame
    faces = detector(rgb_frame)

    # Get the coordinates of each detected face
    for face in faces:
        x = face.left()
        y = face.top()
        w = face.right()
        h = face.bottom()

        # face_recognition uses (top, right, bottom, left) coordinates
        face_loc.append((y, w, h, x))

    # Generate encodings for the detected faces
    face_encoding = face_recognition.face_encodings(rgb_frame, face_loc)

    # Assume that no known face has been recognized yet
    tanindi = False

    # Compare detected faces with the reference face
    for face in face_encoding:
        sonuc = face_recognition.compare_faces([ozlem_enc], face)

        if sonuc[0]:
            tanindi = True

    # Send the recognition result to STM32
    # '1': Known face
    # '0': Unknown face
    # '2': No face detected

    if tanindi:

        # Turn on the green LED and display ACCESS GRANTED
        if send_packet('1'):
            print("ACCESS GRANTED")
        else:
            print("COMMUNICATION ERROR")

    elif len(face_encoding) > 0:

        # Turn on the red LED and display ACCESS DENIED
        if send_packet('0'):
            print("ACCESS DENIED")
        else:
            print("COMMUNICATION ERROR")

    else:

        # Turn off both LEDs when no face is detected
        if send_packet('2'):
            print("NO FACE DETECTED")
        else:
            print("COMMUNICATION ERROR")

    # Display the camera frame
    cv2.imshow("Face Recognition", frame)

    # Press 'q' to exit
    if cv2.waitKey(10) & 0xFF == ord("q"):
        break


# Send the idle status before closing the application
send_packet('2')

# Close the UART connection
stm.close()

# Release the camera and close all windows
cap.release()
cv2.destroyAllWindows()